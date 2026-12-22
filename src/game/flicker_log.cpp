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
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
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

    // Lists the game builds anew each frame, so a new address every frame: the
    // per-frame Mtx pools and display lists (0x801298C0-0x80157F80), each
    // object's lights (func_800AA058's three buffers at 0x8017CEE0,
    // 0x8018CEE0, 0x8019CEE0), and the display lists moved above 8 MB.
    bool per_frame(uint32_t list) {
        return (list >= 0x801298C0u && list < 0x80158000u) || (list >= 0x8017C000u && list < 0x801AD000u) ||
            (list >= 0x80C00000u && list < 0x80E00000u);
    }

    struct Draw {
        uint32_t view;
        uint32_t dl;
        uint32_t mtx;
        int32_t place[3];
    };

    struct Frame {
        uint64_t number = 0;
        double seconds = 0;
        std::vector<Draw> draws;
        std::unordered_set<uint64_t> keys;                                  // view, list, place
        std::unordered_map<uint64_t, std::vector<uint32_t>> lists_at;       // view, place -> lists
        std::vector<std::pair<bool, double>> eyes;                           // per view: found, x y z below
        std::vector<std::array<double, 3>> eye_at;
    };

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
            else if (op == 0xDE) { // G_DL
                const uint32_t target = k0(resolve(w1));
                const bool viewport = (w1 >> 24) == 0x01 && (w1 & 0xFFFFFF) < 0x400;
                if (((w0 >> 16) & 0xFF) == 0) {
                    if (view >= 0 && modelview != 0 && stack.size() == modelview_depth && !viewport && !per_frame(target)) {
                        Draw d{ (uint32_t)view, target, modelview, {} };
                        translation(rdram, modelview, d.place);
                        frame.draws.push_back(d);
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
        char text[512];
        std::snprintf(text, sizeof(text),
            "%8.2fs frame %llu view %u: %d-frame gap, list %08X mtx %08X at %d,%d,%d, %.0f away; "
            "other lists there kept %d of %d%s%s",
            missing.seconds, (unsigned long long)missing.number, d.view, gap, d.dl, d.mtx, d.place[0], d.place[1], d.place[2],
            distance, others_kept, others, extra.empty() ? "" : "; only in the gap:", extra.c_str());
        line(text);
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
        for (const Draw& d : frame.draws) {
            frame.keys.insert(draw_key(d));
            frame.lists_at[place_key(d.view, d.place)].push_back(d.dl);
        }
        for (int i = kHistory - 1; i > 0; i--) {
            history[i] = std::move(history[i - 1]);
        }
        history[0] = std::move(frame);
        frames_kept = std::min(frames_kept + 1, kHistory);
        if (frames_kept < 3) {
            return;
        }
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
