// Flicker log (testing; GitHub issue 7): BTGA_FLICKER_LOG=<file> writes down
// every model the game stops drawing for one or two frames while it's drawn
// in the frames before and after, the way buildings briefly show their
// destroyed look. Off unless set; it only reads the frames.
//
// Each frame (each display list on its way to the renderer, before the sky's
// changes) it lists the game's draws: every display-list call made at the
// level of the last modelview matrix load (the queue walker func_8007B65C
// emits a record's gSPMatrix, then its model's lists), keyed by view, list
// address and the matrix's translation (the model's place in the world). A
// key drawn two frames ago and now but not in the frame between is a
// one-frame gap; drawn three frames ago and now but not in the two between,
// a two-frame gap. For each gap the line says:
// - when (seconds since the log started, frame), view, list and matrix;
// - where, and how far from that view's camera (solved from its projection);
// - the other lists at that place in the gap frame: how many of those drawn
//   around it were still there (some: one piece of the object went, as a
//   two-piece object's second piece did in round 223; none: the whole object
//   went), and any drawn there only in the gap frame (a different model in
//   its place: a damaged one, or another detail level).
// Moving things (tanks, effects) change place every frame, so they never
// show as gaps. Pausing the game writes a "paused" line: a mark for where
// a flicker was just seen. At most 20,000 lines.
//
// Map objects (round 240): with the log on, the scenery pass (func_800AF978,
// once per view) also notes what it decided for each object, and the line
// for a map object's gap ends with those decisions in the frame before and
// the first frame without it ("game:"), one group per pass:
//   L  in the game's visible list (func_800ABE6C)  K  kept in it by the hold
//   V  visited by the per-object loop              B  its per-view bit set
//   b  its per-view bit clear (skipped)            P  passed func_800AC538
//   F  failed it                                   H  failed, kept by the hold
//   D  went on to be queued (lights, model)        -  not seen in that pass
// The line also says where the object's origin is on screen in the gap
// frame ("screen x, y" through that view's projection: -1 to 1 is the
// game's 4:3 picture, widescreen shows x out to "sides"), or that it's
// behind the camera: a model gone while off screen can't be seen.
// Each pass is matched to its frame by a no-op mark in the display list
// (G_RDPPIPESYNC with 0xBE in its second word's top byte), written at the
// end of the draw queue's walk; only with the log on.
//
// Round 241: only lists that draw triangles count, and a model drawn with
// another texture, palette or colour for one to three frames gets a "LOOK"
// line. Buildings that can be destroyed are drawn by their entity with a pool
// Mtx, so their lines have no "game:" part.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "recomp.h"

#include "btga_config.h"

namespace {
    uint32_t k0(uint32_t address) {
        return (address & 0x1FFFFFFFu) | 0x80000000u;
    }

    uint32_t word(uint8_t* rdram, uint32_t address) {
        return (uint32_t)MEM_W(0, (gpr)(int32_t)k0(address));
    }

    // An Mtx's translation (row 3, s15.16).
    void translation(uint8_t* rdram, uint32_t m, int32_t (&out)[3]) {
        for (int i = 0; i < 3; i++) {
            const uint32_t hi = (uint16_t)MEM_H(0, (gpr)(int32_t)(m + (12 + i) * 2));
            const uint32_t lo = (uint16_t)MEM_H(0, (gpr)(int32_t)(m + 32 + (12 + i) * 2));
            out[i] = (int32_t)std::lround((int32_t)((hi << 16) | lo) / 65536.0);
        }
    }

    // An Mtx as 16 doubles, row-major (s15.16: integer halves, then fractions).
    std::array<double, 16> matrix(uint8_t* rdram, uint32_t m) {
        std::array<double, 16> out{};
        for (int i = 0; i < 16; i++) {
            const uint32_t hi = (uint16_t)MEM_H(0, (gpr)(int32_t)(m + i * 2));
            const uint32_t lo = (uint16_t)MEM_H(0, (gpr)(int32_t)(m + 32 + i * 2));
            out[i] = (int32_t)((hi << 16) | lo) / 65536.0;
        }
        return out;
    }

    // Lists the game builds anew each frame, so a new address every frame: the
    // per-frame Mtx pools and display lists (0x801298C0-0x80157F80), each
    // object's lights (func_800AA058's three buffers at 0x8017CEE0,
    // 0x8018CEE0, 0x8019CEE0), and the display lists moved above 8 MB.
    bool per_frame(uint32_t list) {
        return (list >= 0x801298C0u && list < 0x80158000u) || (list >= 0x8017C000u && list < 0x801AD000u) ||
            (list >= 0x80C00000u && list < 0x80E00000u);
    }

    // What a draw's first triangle is drawn with.
    struct Look {
        uint32_t texture = 0;  // the image loaded where the render tile points
        uint32_t tile = 0;     // its format, size and line (G_SETTILE's first word)
        uint32_t tlut = 0;     // the palette image loaded last
        uint32_t palette = 0;  // the tile's palette number (the object's +0x4D & 0xF)
        uint32_t state[7] = {}; // combiner, othermodes, geometry mode, prim and env colour
        uint64_t lights = 0;   // the lights' contents
    };

    struct Draw {
        uint32_t view;
        uint32_t dl;
        uint32_t mtx;
        int32_t place[3];
        bool triangles = false; // a model; else a material, texture or light list
        Look look;
    };

    struct Frame {
        uint64_t number = 0;
        double seconds = 0;
        std::vector<Draw> draws;
        std::unordered_set<uint64_t> keys;                                  // view, list, place
        std::unordered_map<uint64_t, Look> looks;                            // by that key and its repeat
        std::unordered_map<uint64_t, std::vector<uint32_t>> lists_at;       // view, place -> lists
        std::vector<std::pair<bool, double>> eyes;                           // per view: found, x y z below
        std::vector<std::array<double, 3>> eye_at;
        std::vector<std::array<double, 16>> projection;                      // per view, row-major
        std::vector<uint32_t> passes;                                        // scenery passes' marks
    };

    // The scenery passes' decisions (game thread), by mark.
    enum : uint8_t {
        kListed = 0x01, kListHeld = 0x02, kVisited = 0x04, kBitChecked = 0x08,
        kBitSet = 0x10, kPassed = 0x20, kHeld = 0x40, kQueued = 0x80,
    };
    struct Pass {
        uint32_t mark = 0; // 0 until the queue walk that follows it
        uint32_t view = 0;
        std::unordered_map<uint32_t, uint8_t> objects; // record address -> decisions
    };
    std::mutex passes_mutex;
    std::deque<Pass> passes;   // newest last
    uint32_t next_mark = 1;
    constexpr size_t kMaxPasses = 256;

    bool logging() {
        static const bool on = [] {
            const char* path = std::getenv("BTGA_FLICKER_LOG");
            return path != nullptr && *path != '\0';
        }();
        return on;
    }

    void note(uint32_t object, uint8_t bits) {
        std::lock_guard<std::mutex> lock(passes_mutex);
        if (!passes.empty() && passes.back().mark == 0) {
            passes.back().objects[object] |= bits;
        }
    }

    std::string decisions(uint8_t d) {
        std::string s;
        if (d & kListed) s += 'L';
        if (d & kListHeld) s += 'K';
        if (d & kVisited) s += 'V';
        if (d & kBitChecked) s += (d & kBitSet) ? 'B' : 'b';
        if (d & kPassed) s += 'P';
        else if (d & kHeld) s += 'H';
        else if ((d & kBitSet) != 0) s += 'F';
        if (d & kQueued) s += 'D';
        return s.empty() ? "-" : s;
    }

    // The decisions about `object` in a frame's passes: " v0 VBP" per pass.
    std::string frame_decisions(const std::vector<uint32_t>& marks, uint32_t object) {
        std::string s;
        std::lock_guard<std::mutex> lock(passes_mutex);
        for (uint32_t mark : marks) {
            for (const Pass& p : passes) {
                if (p.mark != mark) {
                    continue;
                }
                auto it = p.objects.find(object);
                char buf[32];
                std::snprintf(buf, sizeof(buf), " v%u %s", p.view,
                    it != p.objects.end() ? decisions(it->second).c_str() : "-");
                s += buf;
            }
        }
        return s.empty() ? " (no pass)" : s;
    }

    uint64_t place_key(uint32_t view, const int32_t (&p)[3]) {
        uint64_t h = 1469598103934665603ull;
        for (uint64_t v : { (uint64_t)view, (uint64_t)(uint32_t)p[0], (uint64_t)(uint32_t)p[1], (uint64_t)(uint32_t)p[2] }) {
            h = (h ^ v) * 1099511628211ull;
        }
        return h;
    }

    uint64_t draw_key(const Draw& d) {
        return (place_key(d.view, d.place) ^ d.dl) * 1099511628211ull;
    }

    constexpr int kMaxCommands = 200000;
    constexpr int kMaxLines = 20000;

    FILE* out = nullptr;
    int lines = 0;
    uint64_t frame_number = 0;
    std::chrono::steady_clock::time_point started;
    constexpr int kHistory = 8;
    Frame history[kHistory]; // [0] newest
    int frames_kept = 0;

    bool read_frame(uint8_t* rdram, uint32_t root, Frame& frame) {
        std::vector<uint32_t> stack;
        uint32_t segments[16] = {};
        auto resolve = [&](uint32_t a) {
            if ((a >> 24) < 16 && a < 0x80000000u) {
                return segments[a >> 24] + (a & 0xFFFFFF);
            }
            return a;
        };
        int view = -1;
        uint32_t modelview = 0;
        size_t modelview_depth = 0;
        // The state a triangle is drawn with.
        int drawing = -1;            // the draw being walked
        size_t drawing_depth = 0;
        uint32_t image = 0, tlut = 0, texture_tile = 0;
        uint32_t tile0[8] = {}, tile1[8] = {};
        std::unordered_map<uint32_t, uint32_t> loaded; // TMEM word -> image
        uint32_t combine[2] = {}, modes[2] = {}, geometry = 0, prim = 0, env = 0;
        std::array<uint64_t, 10> lights{};
        auto mix = [](uint64_t h, uint64_t v) { return (h ^ v) * 1099511628211ull; };
        uint32_t address = k0(root);
        for (int n = 0; n < kMaxCommands; n++) {
            const uint32_t w0 = word(rdram, address), w1 = word(rdram, address + 4);
            const uint32_t op = w0 >> 24;
            if (op == 0xDB && ((w0 >> 16) & 0xFF) == 6) { // G_MOVEWORD, a segment
                segments[(w0 & 0xFFFF) / 4 & 15] = w1;
            }
            else if (op == 0xDA) { // G_MTX
                const uint32_t target = k0(resolve(w1));
                if ((w0 & 0x04) != 0 && (w0 & 0x02) != 0) { // a projection loaded
                    // A view is a 3D camera (the same one loaded again keeps its
                    // number); draws under a 2D projection (the HUD) aren't kept.
                    double eye[3];
                    view = -1;
                    if (btga::view_camera(rdram, target, eye)) {
                        for (size_t v = 0; v < frame.eye_at.size() && view < 0; v++) {
                            const auto& e = frame.eye_at[v];
                            if (std::fabs(e[0] - eye[0]) < 1 && std::fabs(e[1] - eye[1]) < 1 && std::fabs(e[2] - eye[2]) < 1) {
                                view = (int)v;
                            }
                        }
                        if (view < 0) {
                            view = (int)frame.eye_at.size();
                            frame.eyes.emplace_back(true, 0.0);
                            frame.eye_at.push_back({ eye[0], eye[1], eye[2] });
                            frame.projection.push_back(matrix(rdram, target));
                        }
                    }
                }
                else if ((w0 & 0x04) != 0) {
                    // a projection multiplied: leave the view as it is
                }
                else {
                    modelview = target;
                    modelview_depth = stack.size();
                }
            }
            else if (op == 0x05 || op == 0x06 || op == 0x07) { // triangles
                if (drawing >= 0 && !frame.draws[drawing].triangles) {
                    Draw& d = frame.draws[drawing];
                    d.triangles = true;
                    const uint32_t t0 = tile0[texture_tile], t1 = tile1[texture_tile];
                    auto it = loaded.find(t0 & 0x1FF);
                    d.look.texture = it != loaded.end() ? it->second : 0;
                    d.look.tile = t0;
                    d.look.palette = (t1 >> 20) & 0xF;
                    d.look.tlut = ((t0 >> 21) & 7) == 2 ? tlut : 0; // only a CI tile uses it
                    // Only what the combiner reads: the rest is left over from the
                    // draw before and doesn't show.
                    const uint32_t c0 = combine[0], c1 = combine[1];
                    const uint32_t colour[8] = { (c0 >> 20) & 15, (c1 >> 28) & 15, (c0 >> 15) & 31, (c1 >> 15) & 7,
                        (c0 >> 5) & 15, (c1 >> 24) & 15, c0 & 31, (c1 >> 6) & 7 };
                    const uint32_t alpha[8] = { (c0 >> 12) & 7, (c1 >> 12) & 7, (c0 >> 9) & 7, (c1 >> 9) & 7,
                        (c1 >> 21) & 7, (c1 >> 3) & 7, (c1 >> 18) & 7, c1 & 7 };
                    auto reads = [&](uint32_t input, uint32_t input_alpha) {
                        for (int k = 0; k < 8; k++) {
                            if (colour[k] == input || alpha[k] == input || (k % 4 == 2 && colour[k] == input_alpha)) {
                                return true;
                            }
                        }
                        return false;
                    };
                    if (!reads(1, 8) && !reads(2, 9)) {
                        d.look.texture = d.look.tile = d.look.tlut = d.look.palette = 0;
                    }
                    const uint32_t state[7] = { combine[0], combine[1], modes[0], modes[1], geometry,
                        reads(3, 10) ? prim : 0, reads(5, 12) ? env : 0 };
                    std::copy(std::begin(state), std::end(state), d.look.state);
                    uint64_t h = 1469598103934665603ull;
                    for (uint64_t v : lights) {
                        h = mix(h, v);
                    }
                    d.look.lights = (geometry & 0x20000) != 0 ? h : 0; // G_LIGHTING
                }
            }
            else if (op == 0xFD) { image = k0(resolve(w1)); }
            else if (op == 0xF5) { tile0[(w1 >> 24) & 7] = w0; tile1[(w1 >> 24) & 7] = w1; }
            else if (op == 0xF3 || op == 0xF4) { loaded[tile0[(w1 >> 24) & 7] & 0x1FF] = image; }
            else if (op == 0xF0) { tlut = image; }
            else if (op == 0xD7) { texture_tile = (w0 >> 8) & 7; }
            else if (op == 0xFC) { combine[0] = w0; combine[1] = w1; }
            else if (op == 0xE2 || op == 0xE3) { // othermode: only the bits it sets
                const uint32_t len = (w0 & 0xFF) + 1, shift = 32 - len - ((w0 >> 8) & 0xFF);
                const uint32_t mask = (len >= 32 ? 0xFFFFFFFFu : ((1u << len) - 1)) << (shift & 31);
                uint32_t& m = modes[op - 0xE2];
                m = (m & ~mask) | (w1 & mask);
            }
            else if (op == 0xD9) { geometry = (geometry & (w0 & 0xFFFFFF)) | w1; }
            else if (op == 0xFA) { prim = w1; }
            else if (op == 0xFB) { env = w1; }
            else if (op == 0xDC && (w0 & 0xFF) == 0x0A) { // G_MOVEMEM, a light
                const uint32_t slot = ((w0 >> 8) & 0xFF) * 8 / 24, from = k0(resolve(w1));
                if (slot < lights.size()) {
                    lights[slot] = ((uint64_t)word(rdram, from) << 32 | word(rdram, from + 8)) ^ ((uint64_t)word(rdram, from + 4) << 7);
                }
            }
            else if (op == 0xE7 && (w1 >> 24) == 0xBE) { // a scenery pass's mark
                frame.passes.push_back(w1 & 0xFFFFFF);
            }
            else if (op == 0xDE) { // G_DL
                const uint32_t target = k0(resolve(w1));
                const bool viewport = (w1 >> 24) == 0x01 && (w1 & 0xFFFFFF) < 0x400;
                if (((w0 >> 16) & 0xFF) == 0) {
                    if (view >= 0 && modelview != 0 && stack.size() == modelview_depth && !viewport && !per_frame(target)) {
                        Draw d{ (uint32_t)view, target, modelview, {}, false, {} };
                        translation(rdram, modelview, d.place);
                        frame.draws.push_back(d);
                        drawing = (int)frame.draws.size() - 1;
                        drawing_depth = stack.size();
                    }
                    if (stack.size() >= 18) {
                        return false;
                    }
                    stack.push_back(address + 8);
                }
                address = target;
                continue;
            }
            else if (op == 0xDF) { // G_ENDDL
                if (stack.empty()) {
                    return true;
                }
                address = stack.back();
                stack.pop_back();
                if (drawing >= 0 && stack.size() <= drawing_depth) {
                    drawing = -1;
                }
                continue;
            }
            address += 8;
        }
        return false;
    }

    void line(const char* text) {
        if (lines >= kMaxLines) {
            return;
        }
        std::fputs(text, out);
        std::fputc('\n', out);
        if (++lines == kMaxLines) {
            std::fputs("(log full)\n", out);
        }
        std::fflush(out);
    }

    // `gap` (1 or 2 frames): draw `d`, in history[0] and history[gap + 1],
    // missing from history[1..gap].
    void report(const Draw& d, int gap) {
        const Frame& missing = history[gap]; // the first frame without it
        const Frame& before = history[gap + 1];
        const Frame& after = history[0];
        const uint64_t place = place_key(d.view, d.place);
        // Animated: its lists there changed in 5 or more of the last 7 steps
        // (models cycling through lists, the HUD's spinning icons).
        auto sorted_lists = [&](const Frame& f) {
            auto it = f.lists_at.find(place);
            std::vector<uint32_t> v = it != f.lists_at.end() ? it->second : std::vector<uint32_t>{};
            std::sort(v.begin(), v.end());
            return v;
        };
        int changes = 0;
        for (int i = 0; i + 1 < frames_kept; i++) {
            changes += sorted_lists(history[i]) != sorted_lists(history[i + 1]) ? 1 : 0;
        }
        if (changes >= 5) { // a gap itself is 2 changes
            return;
        }
        double distance = -1;
        if (d.view < missing.eyes.size() && missing.eyes[d.view].first) {
            const auto& e = missing.eye_at[d.view];
            distance = std::sqrt((d.place[0] - e[0]) * (d.place[0] - e[0]) + (d.place[1] - e[1]) * (d.place[1] - e[1]) +
                (d.place[2] - e[2]) * (d.place[2] - e[2]));
        }
        // The lists at that place around the gap, and in it.
        auto lists = [&](const Frame& f) {
            auto it = f.lists_at.find(place);
            return it != f.lists_at.end() ? it->second : std::vector<uint32_t>{};
        };
        const std::vector<uint32_t> around_before = lists(before), around_after = lists(after), in_gap = lists(missing);
        auto contains = [](const std::vector<uint32_t>& v, uint32_t x) {
            for (uint32_t y : v) {
                if (y == x) {
                    return true;
                }
            }
            return false;
        };
        int others = 0, others_kept = 0;
        for (uint32_t list : around_before) {
            if (list != d.dl && contains(around_after, list)) {
                others++;
                others_kept += contains(in_gap, list) ? 1 : 0;
            }
        }
        std::string extra;
        for (uint32_t list : in_gap) {
            if (!contains(around_before, list) && !contains(around_after, list)) {
                char buf[16];
                std::snprintf(buf, sizeof(buf), " %08X", list);
                extra += buf;
            }
        }
        // Where it is on screen in the gap frame (the view's projection, the
        // game's 4:3: x from -1 to 1 across the 4:3 area, widescreen showing out
        // to the side value; y from -1 to 1), from its origin: a big model can
        // be partly on screen with its origin off it.
        std::string screen;
        if (d.view < missing.projection.size()) {
            const auto& m = missing.projection[d.view];
            double c[4];
            for (int j = 0; j < 4; j++) {
                c[j] = d.place[0] * m[0 * 4 + j] + d.place[1] * m[1 * 4 + j] + d.place[2] * m[2 * 4 + j] + m[3 * 4 + j];
            }
            char buf[96];
            if (c[3] <= 0) {
                std::snprintf(buf, sizeof(buf), "; behind the camera");
            }
            else {
                std::snprintf(buf, sizeof(buf), "; screen x %.2f y %.2f (sides %.2f)", c[0] / c[3], c[1] / c[3],
                    std::max(1.0f, btga::window_widescreen_scale()));
            }
            screen = buf;
        }
        // A map object (its record starts with its Mtx): the scenery passes'
        // decisions about it, before and in the gap.
        std::string game;
        if (!per_frame(d.mtx) && (!before.passes.empty() || !missing.passes.empty())) {
            game = "; game:" + frame_decisions(before.passes, d.mtx) + " |" + frame_decisions(missing.passes, d.mtx);
        }
        char text[768];
        std::snprintf(text, sizeof(text),
            "%8.2fs frame %llu view %u: %d-frame gap, list %08X mtx %08X at %d,%d,%d, %.0f away; "
            "other lists there kept %d of %d%s%s%s%s",
            missing.seconds, (unsigned long long)missing.number, d.view, gap, d.dl, d.mtx, d.place[0], d.place[1], d.place[2],
            distance, others_kept, others, extra.empty() ? "" : "; only in the gap:", extra.c_str(), screen.c_str(), game.c_str());
        line(text);
    }

    // Models drawn with another look (texture, palette, mode) for one to three
    // frames and then with the first one again. Lights change with every
    // explosion nearby, so those are only counted.
    void report_looks() {
        std::unordered_set<uint64_t> seen;
        int lights = 0;
        for (const Draw& d : history[0].draws) {
            uint64_t key = draw_key(d);
            while (!seen.insert(key).second) {
                key = key * 1099511628211ull + 1;
            }
            auto look = [&](int i) -> const Look* {
                auto it = history[i].looks.find(key);
                return it != history[i].looks.end() ? &it->second : nullptr;
            };
            auto same = [](const Look& a, const Look& b) {
                return a.texture == b.texture && a.tile == b.tile && a.tlut == b.tlut && a.palette == b.palette && std::equal(a.state, a.state + 7, b.state);
            };
            const Look* now = look(0);
            const Look* odd = look(1);
            if (now == nullptr || odd == nullptr) {
                continue;
            }
            if (same(*now, *odd)) {
                const Look* before = look(2);
                lights += before != nullptr && before->lights == now->lights && odd->lights != now->lights ? 1 : 0;
                continue;
            }
            for (int n = 1; n <= 3 && n + 1 < frames_kept; n++) {
                const Look* before = look(n + 1);
                if (before == nullptr) {
                    break;
                }
                if (!same(*before, *now)) {
                    continue;
                }
                std::string what;
                char buf[96];
                auto part = [&](const char* name, uint32_t a, uint32_t b) {
                    if (a != b) {
                        std::snprintf(buf, sizeof(buf), " %s %X->%X", name, a, b);
                        what += buf;
                    }
                };
                part("texture", now->texture, odd->texture);
                part("tile", now->tile, odd->tile);
                part("tlut", now->tlut, odd->tlut);
                part("palette", now->palette, odd->palette);
                static const char* names[7] = { "combine", "combine2", "modeL", "modeH", "geometry", "prim", "env" };
                for (int k = 0; k < 7; k++) {
                    part(names[k], now->state[k], odd->state[k]);
                }
                char text[512];
                std::snprintf(text, sizeof(text), "%8.2fs frame %llu view %u: LOOK for %d frame%s, list %08X mtx %08X at %d,%d,%d:%s",
                    history[1].seconds, (unsigned long long)history[1].number, d.view, n, n > 1 ? "s" : "", d.dl, d.mtx,
                    d.place[0], d.place[1], d.place[2], what.c_str());
                line(text);
                break;
            }
        }
        if (lights > 0) {
            char text[128];
            std::snprintf(text, sizeof(text), "%8.2fs frame %llu: LIGHTS on %d models for 1 frame",
                history[1].seconds, (unsigned long long)history[1].number, lights);
            line(text);
        }
    }
}

namespace btga {
    void flicker_log_frame(uint8_t* rdram, uint32_t root) {
        static const char* path = std::getenv("BTGA_FLICKER_LOG");
        static bool opened = false;
        if (path == nullptr || *path == '\0' || rdram == nullptr) {
            return;
        }
        if (!opened) {
            opened = true;
            out = std::fopen(path, "w");
            started = std::chrono::steady_clock::now();
            if (out != nullptr) {
                char text[160];
                std::snprintf(text, sizeof(text), "Flicker log: Draw Distance %d, Steady Distant Scenery %d",
                    btga::draw_distance_level(), btga::steady_scenery() ? 1 : 0);
                line(text);
            }
        }
        if (out == nullptr) {
            return;
        }
        // A mark: pause the game right after seeing it (play state 5, as
        // src/netplay/own_view.cpp reads it).
        static uint32_t last_state = 0;
        const uint32_t state = word(rdram, 0x802195C8);
        if (state != last_state) {
            if (state == 5) {
                char text[96];
                std::snprintf(text, sizeof(text), "%8.2fs ---- paused ----",
                    std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
                line(text);
            }
            last_state = state;
        }
        Frame frame;
        if (!read_frame(rdram, root, frame) || frame.eyes.empty()) {
            return; // no 3D view (menus, loading)
        }
        frame.number = ++frame_number;
        frame.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        // Only the models: the queue walk also calls material, texture and
        // light lists there, each only when it changes from the draw before,
        // so which object they follow depends on the order (round 241).
        frame.draws.erase(std::remove_if(frame.draws.begin(), frame.draws.end(),
            [](const Draw& d) { return !d.triangles; }), frame.draws.end());
        for (const Draw& d : frame.draws) {
            frame.keys.insert(draw_key(d));
            frame.lists_at[place_key(d.view, d.place)].push_back(d.dl);
            uint64_t key = draw_key(d);
            while (!frame.looks.emplace(key, d.look).second) {
                key = key * 1099511628211ull + 1; // the same model drawn there again
            }
        }
        for (int i = kHistory - 1; i > 0; i--) {
            history[i] = std::move(history[i - 1]);
        }
        history[0] = std::move(frame);
        frames_kept = std::min(frames_kept + 1, kHistory);
        if (frames_kept < 3) {
            return;
        }
        report_looks();
        std::unordered_set<uint64_t> reported;
        for (const Draw& d : history[0].draws) {
            const uint64_t key = draw_key(d);
            if (history[1].keys.count(key) != 0 || !reported.insert(key).second) {
                continue;
            }
            if (history[2].keys.count(key) != 0) {
                report(d, 1);
            }
            else if (frames_kept >= 4 && history[3].keys.count(key) != 0) {
                report(d, 2);
            }
        }
    }
}

// The scenery pass's notes (round 240). All do nothing unless the log is on.
namespace btga {
    bool flicker_logging() {
        return logging();
    }

    // The end of the draw queue's walk (func_8007B65C's epilogue): marks the
    // passes since the last one, in the display list being built.
    void flicker_scenery_mark(uint8_t* rdram) {
        if (!logging()) {
            return;
        }
        std::lock_guard<std::mutex> lock(passes_mutex);
        bool open = false;
        for (const Pass& p : passes) {
            open |= p.mark == 0;
        }
        if (!open) {
            return;
        }
        const uint32_t mark = next_mark;
        next_mark = (next_mark + 1) & 0xFFFFFF;
        if (next_mark == 0) {
            next_mark = 1;
        }
        for (Pass& p : passes) {
            if (p.mark == 0) {
                p.mark = mark;
            }
        }
        const gpr context = (gpr)(int32_t)word(rdram, 0x80114500);
        const uint32_t head = k0((uint32_t)MEM_W(0xC8, context));
        MEM_W(0, (gpr)(int32_t)head) = (int32_t)0xE7000000u;
        MEM_W(4, (gpr)(int32_t)head) = (int32_t)(0xBE000000u | mark);
        MEM_W(0xC8, context) = (int32_t)(head + 8);
    }

    void flicker_scenery_note(uint32_t object, uint8_t bits) {
        if (logging()) {
            note(object, bits);
        }
    }
}

// func_800AF978's entry: a scenery pass for the view in $a1.
extern "C" void btga_flicker_scenery_pass(uint8_t* rdram, recomp_context* ctx) {
    if (!logging()) {
        return;
    }
    std::lock_guard<std::mutex> lock(passes_mutex);
    Pass p;
    p.view = (uint32_t)ctx->r5;
    passes.push_back(std::move(p));
    while (passes.size() > kMaxPasses) {
        passes.pop_front();
    }
}

// func_800AF978 before 0x800AFD58: the per-object loop reaches the object in $s0.
extern "C" void btga_flicker_scenery_visit(uint8_t* rdram, recomp_context* ctx) {
    btga::flicker_scenery_note((uint32_t)ctx->r16, kVisited);
}

// func_800AF978 before 0x800AFD90: $v0 is the object's per-view bit.
extern "C" void btga_flicker_scenery_bit(uint8_t* rdram, recomp_context* ctx) {
    btga::flicker_scenery_note((uint32_t)ctx->r16, (uint8_t)(kBitChecked | (ctx->r2 != 0 ? kBitSet : 0)));
}

// func_800AF978 before 0x800AFE44: the object passed (or was kept) and its
// lights are made; its model is queued next.
extern "C" void btga_flicker_scenery_queued(uint8_t* rdram, recomp_context* ctx) {
    btga::flicker_scenery_note((uint32_t)ctx->r16, kQueued);
}
