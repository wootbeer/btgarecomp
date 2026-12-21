// Sky (Graphics tab): Original, the game's plain sky colour, or Simple, a
// soft gradient made here: the level's own sky colour at the horizon, a
// little deeper overhead. Off in netplay, where every player's picture is
// the game's own.
//
// The game clears the screen to the level's sky colour (func_8007A250's
// G_SETFILLCOLOR / G_FILLRECT, src/game/widescreen.cpp) and draws the 3D
// over it, view by view: each view's viewport list, its projection (view and
// projection in one G_MTX, src/netplay/own_view.cpp) and its draws. Before
// the renderer reads a frame's display list, the first perspective
// projection load of each view becomes a call to a list of ours: the same
// projection load, then a dome around the camera, drawn with no depth test
// or depth write, so everything the game draws after it covers it. The
// changed command is put back once the renderer has read the list (it reads
// it all in send_dl), so the game's memory is never left changed.
//
// Ours sit at 0x80D00000, memory nothing else uses (the display lists end at
// 0x80CC0000, the runtime's dummy framebuffer starts at 0x80E00000).
//
// Testing switch: BTGA_SKY_LOG=1 logs what each of the first frames found.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <utility>
#include <vector>

#include "recomp.h"
#include "ultramodern/renderer_context.hpp"

#include "btga_config.h"
#include "btga_netplay.h"

namespace {
    std::atomic<int> sky_mode{ 0 };
    uint8_t* sky_rdram = nullptr;

    uint32_t k0(uint32_t address) {
        return (address & 0x1FFFFFFFu) | 0x80000000u;
    }

    uint32_t word(uint8_t* rdram, uint32_t address) {
        return (uint32_t)MEM_W(0, (gpr)(int32_t)k0(address));
    }

    void put(uint8_t* rdram, uint32_t address, uint32_t value) {
        MEM_W(0, (gpr)(int32_t)k0(address)) = (int32_t)value;
    }

    struct Command {
        uint32_t address;
        uint32_t w0, w1;
        uint32_t target; // w1 with its segment resolved (G_MTX)
    };

    constexpr int kMaxCommands = 200000;

    // The frame's commands in the order the renderer meets them (F3DEX2).
    std::vector<Command> walk(uint8_t* rdram, uint32_t root) {
        std::vector<Command> commands;
        std::vector<uint32_t> stack;
        uint32_t segments[16] = {};
        auto resolve = [&](uint32_t a) {
            if ((a >> 24) < 16 && a < 0x80000000u) {
                return segments[a >> 24] + (a & 0xFFFFFF);
            }
            return a;
        };
        uint32_t address = k0(root);
        for (int n = 0; n < kMaxCommands; n++) {
            const uint32_t w0 = word(rdram, address), w1 = word(rdram, address + 4);
            const uint32_t op = w0 >> 24;
            commands.push_back({ address, w0, w1, op == 0xDA ? k0(resolve(w1)) : 0 });
            if (op == 0xDB && ((w0 >> 16) & 0xFF) == 6) { // G_MOVEWORD, a segment
                segments[(w0 & 0xFFFF) / 4 & 15] = w1;
            }
            if (op == 0xDE) { // G_DL
                if (((w0 >> 16) & 0xFF) == 0) {
                    if (stack.size() >= 18) {
                        return {};
                    }
                    stack.push_back(address + 8);
                }
                address = k0(resolve(w1));
                continue;
            }
            if (op == 0xDF) { // G_ENDDL
                if (stack.empty()) {
                    return commands;
                }
                address = stack.back();
                stack.pop_back();
                continue;
            }
            address += 8;
        }
        return {};
    }

    // An Mtx (s15.16, row-major, the integer halves then the fractions).
    double mtx_at(uint8_t* rdram, uint32_t m, int i) {
        const uint32_t hi = (uint16_t)MEM_H(0, (gpr)(int32_t)(m + i * 2));
        const uint32_t lo = (uint16_t)MEM_H(0, (gpr)(int32_t)(m + 32 + i * 2));
        return (int32_t)((hi << 16) | lo) / 65536.0;
    }

    bool put_mtx(uint8_t* rdram, uint32_t m, const double (&v)[16]) {
        for (int i = 0; i < 16; i++) {
            const double f = std::round(v[i] * 65536.0);
            if (!(f > -2147483648.0 && f < 2147483647.0)) {
                return false;
            }
            const int32_t fixed = (int32_t)f;
            MEM_H(0, (gpr)(int32_t)(m + i * 2)) = (int16_t)(fixed >> 16);
            MEM_H(0, (gpr)(int32_t)(m + 32 + i * 2)) = (int16_t)(fixed & 0xFFFF);
        }
        return true;
    }

    // A perspective view-and-projection, row vectors (clip = (x, y, z, 1) M):
    // where the camera is, and how far its far plane is.
    struct Eye {
        double x, y, z;
        double far_distance;
    };

    bool find_eye(uint8_t* rdram, uint32_t m, Eye& eye) {
        double a[4][4];
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) {
                a[r][c] = mtx_at(rdram, m, r * 4 + c);
            }
        }
        // w's direction: none for an orthographic one (the HUD's).
        const double k = std::sqrt(a[0][3] * a[0][3] + a[1][3] * a[1][3] + a[2][3] * a[2][3]);
        if (!(k > 1e-9)) {
            return false;
        }
        // The camera: clip x, y and w are 0 there.
        const int cols[3] = { 0, 1, 3 };
        double s[3][3], rhs[3];
        for (int e = 0; e < 3; e++) {
            for (int i = 0; i < 3; i++) {
                s[e][i] = a[i][cols[e]];
            }
            rhs[e] = -a[3][cols[e]];
        }
        auto det3 = [](const double (&q)[3][3]) {
            return q[0][0] * (q[1][1] * q[2][2] - q[1][2] * q[2][1]) - q[0][1] * (q[1][0] * q[2][2] - q[1][2] * q[2][0]) +
                q[0][2] * (q[1][0] * q[2][1] - q[1][1] * q[2][0]);
        };
        const double d = det3(s);
        if (!(std::fabs(d) > 1e-12)) {
            return false;
        }
        double p[3];
        for (int i = 0; i < 3; i++) {
            double t[3][3];
            for (int e = 0; e < 3; e++) {
                for (int j = 0; j < 3; j++) {
                    t[e][j] = j == i ? rhs[e] : s[e][j];
                }
            }
            p[i] = det3(t) / d;
        }
        // Along the view (where w grows, k a unit), z/w is z0/(k d) + dz/k:
        // the far plane is where that reaches 1.
        const double z0 = p[0] * a[0][2] + p[1] * a[1][2] + p[2] * a[2][2] + a[3][2];
        const double dz = (a[0][3] * a[0][2] + a[1][3] * a[1][2] + a[2][3] * a[2][2]) / k;
        const double far_distance = z0 / (k - dz);
        if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2]) || !(far_distance > 1.0 && far_distance < 1e7)) {
            return false;
        }
        eye = { p[0], p[1], p[2], far_distance };
        return true;
    }

    // The dome: kSegments around, rings from straight down to straight up.
    constexpr int kSegments = 16; // two rings fill the 32-vertex buffer
    constexpr float kRingDegrees[] = { -90.0f, -20.0f, 0.0f, 6.0f, 15.0f, 28.0f, 45.0f, 65.0f, 90.0f };
    constexpr int kRings = sizeof(kRingDegrees) / sizeof(kRingDegrees[0]);
    constexpr double kUnit = 1000.0; // the vertices' radius

    constexpr uint32_t kSkyArea = 0x80D00000;
    constexpr uint32_t kVertices = kSkyArea;            // kRings * kSegments * 16 bytes
    constexpr uint32_t kViewLists = kSkyArea + 0x1000;  // one a view
    constexpr uint32_t kViewListSize = 0x800;
    constexpr uint32_t kViewMatrix = 0x780;             // within a view's list
    constexpr int kMaxViews = 4;

    struct Rgb {
        double r, g, b;
    };

    void write_vertices(uint8_t* rdram, Rgb horizon) {
        // A little deeper and bluer overhead.
        const Rgb zenith = { horizon.r * 0.82, horizon.g * 0.87, horizon.b * 0.95 + (255.0 - horizon.b) * 0.05 };
        uint32_t at = kVertices;
        for (int ring = 0; ring < kRings; ring++) {
            const double elevation = kRingDegrees[ring] * 3.14159265358979 / 180.0;
            const double t = elevation > 0.0 ? std::pow(std::sin(elevation), 0.7) : 0.0;
            const auto channel = [t](double h, double z) { return (uint32_t)std::clamp(std::lround(h + (z - h) * t), 0L, 255L); };
            const uint32_t rgba = (channel(horizon.r, zenith.r) << 24) | (channel(horizon.g, zenith.g) << 16) |
                (channel(horizon.b, zenith.b) << 8) | 0xFF;
            for (int s = 0; s < kSegments; s++) {
                const double around = s * 2.0 * 3.14159265358979 / kSegments;
                const int16_t x = (int16_t)std::lround(kUnit * std::cos(elevation) * std::cos(around));
                const int16_t y = (int16_t)std::lround(kUnit * std::sin(elevation));
                const int16_t z = (int16_t)std::lround(kUnit * std::cos(elevation) * std::sin(around));
                put(rdram, at, ((uint32_t)(uint16_t)x << 16) | (uint16_t)y);
                put(rdram, at + 4, (uint32_t)(uint16_t)z << 16);
                put(rdram, at + 8, 0);
                put(rdram, at + 12, rgba);
                at += 16;
            }
        }
    }

    struct ListWriter {
        uint8_t* rdram;
        uint32_t at;
        uint32_t end;
        bool cmd(uint32_t w0, uint32_t w1) {
            if (at + 8 > end) {
                return false;
            }
            put(rdram, at, w0);
            put(rdram, at + 4, w1);
            at += 8;
            return true;
        }
    };

    // View `view`'s list: the game's projection load `original`, then the
    // dome around `eye`. Its address, or 0.
    uint32_t write_view_list(uint8_t* rdram, int view, const Command& original, const Eye& eye) {
        const uint32_t list = kViewLists + (uint32_t)view * kViewListSize;
        const uint32_t matrix = list + kViewMatrix;
        // Well inside the far plane, so none of it is cut off there.
        const double radius = eye.far_distance * 0.5;
        const double scale = radius / kUnit;
        const double model[16] = {
            scale, 0, 0, 0,
            0, scale, 0, 0,
            0, 0, scale, 0,
            eye.x, eye.y, eye.z, 1,
        };
        if (!put_mtx(rdram, matrix, model)) {
            return 0;
        }
        auto phys = [](uint32_t a) { return a & 0x1FFFFFFFu; };
        ListWriter out{ rdram, list, matrix };
        bool ok = out.cmd(original.w0, original.w1);           // the game's projection, as it was
        ok = ok && out.cmd(0xE0525464, 0x10000064);            // gEXEnable
        ok = ok && out.cmd(0xE7000000, 0);                     // gDPPipeSync
        ok = ok && out.cmd(0x64000029, 0);                     // gEXPushGeometryMode
        ok = ok && out.cmd(0x64000019, 0);                     // gEXPushOtherMode
        ok = ok && out.cmd(0x6400001B, 0);                     // gEXPushCombineMode
        // gSPGeometryMode: shaded, smooth; no depth, culling, fog, lighting
        // or texture coordinate generation.
        ok = ok && out.cmd(0xD9000000 | (~(0x00000001u | 0x00000004u | 0x00000600u | 0x00010000u | 0x00020000u | 0x00040000u |
            0x00080000u | 0x00200000u) & 0xFFFFFF), 0x00200004u);
        // gDPSetOtherMode: one cycle, perspective, no dithering;
        // G_RM_OPA_SURF, G_RM_OPA_SURF2 (opaque, no depth compare or update).
        ok = ok && out.cmd(0xEF000000 | 0x00082CF0u, 0x0F0A4000u);
        ok = ok && out.cmd(0xFCFFFFFF, 0xFFFE793C);            // gDPSetCombineMode(G_CC_SHADE, G_CC_SHADE)
        // gEXMatrixGroupNoInterpolate(G_EX_PUSH, G_MTX_MODELVIEW, G_EX_EDIT_NONE):
        // the dome only follows the camera, whose turning RT64 smooths anyway.
        ok = ok && out.cmd(0x6400000C, 0);
        ok = ok && out.cmd(0x1, 0);
        ok = ok && out.cmd(0xDA380002, phys(matrix));          // gSPMatrix(G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_PUSH)
        for (int ring = 0; ring + 1 < kRings && ok; ring++) {
            const uint32_t lower = kVertices + (uint32_t)(ring * kSegments) * 16;
            const uint32_t upper = lower + kSegments * 16;
            ok = ok && out.cmd(0x01000000 | (kSegments << 12) | ((0 + kSegments) << 1), phys(lower));          // gSPVertex(lower, kSegments, 0)
            ok = ok && out.cmd(0x01000000 | (kSegments << 12) | ((kSegments + kSegments) << 1), phys(upper)); // gSPVertex(upper, kSegments, kSegments)
            for (int s = 0; s < kSegments && ok; s++) {
                const uint32_t a0 = s, a1 = (s + 1) % kSegments, b0 = kSegments + s, b1 = kSegments + (s + 1) % kSegments;
                ok = out.cmd(0x06000000 | (a0 * 2) << 16 | (a1 * 2) << 8 | (b1 * 2),   // gSP2Triangles
                    (a0 * 2) << 16 | (b1 * 2) << 8 | (b0 * 2));
            }
        }
        ok = ok && out.cmd(0xD8380002, 64);                    // gSPPopMatrix(G_MTX_MODELVIEW)
        ok = ok && out.cmd(0x6400000D, 1);                     // gEXPopMatrixGroup(G_MTX_MODELVIEW)
        ok = ok && out.cmd(0xE7000000, 0);                     // gDPPipeSync
        ok = ok && out.cmd(0x6400001C, 0);                     // gEXPopCombineMode
        ok = ok && out.cmd(0x6400001A, 0);                     // gEXPopOtherMode
        ok = ok && out.cmd(0x6400002A, 0);                     // gEXPopGeometryMode
        ok = ok && out.cmd(0xDF000000, 0);                     // gSPEndDisplayList
        return ok ? list : 0;
    }

    bool is_viewport_call(const Command& c) {
        return (c.w0 >> 24) == 0xDE && ((c.w0 >> 16) & 0xFF) == 0 && (c.w1 >> 24) == 0x01 && (c.w1 & 0xFFFFFF) >= 0x80 &&
            (c.w1 & 0xFFFFFF) < 0x400;
    }

    // G_MTX, a projection loaded (not multiplied).
    bool is_projection_load(const Command& c) {
        return (c.w0 >> 24) == 0xDA && (c.w0 & 0x04) != 0 && (c.w0 & 0x02) != 0;
    }

    Rgb from_rgba8888(uint32_t c) {
        return { (double)(c >> 24), (double)((c >> 16) & 0xFF), (double)((c >> 8) & 0xFF) };
    }

    Rgb from_rgba5551(uint32_t c) {
        const auto five = [](uint32_t v) { return (double)((v << 3) | (v >> 2)); };
        return { five((c >> 11) & 0x1F), five((c >> 6) & 0x1F), five((c >> 1) & 0x1F) };
    }

    // The play state (src/netplay/own_view.cpp): 7 the match's start, 3
    // playing, 5 paused.
    constexpr uint32_t kPlayState = 0x802195C8;

    // The words changed for this frame, as they were.
    std::vector<std::pair<uint32_t, uint64_t>> changed;

    void set_command(uint8_t* rdram, uint32_t address, uint32_t w0, uint32_t w1) {
        changed.emplace_back(address, ((uint64_t)word(rdram, address) << 32) | word(rdram, address + 4));
        put(rdram, address, w0);
        put(rdram, address + 4, w1);
    }

    int logged_frames = 0;

    void add_sky(uint8_t* rdram, uint32_t root) {
        static const bool log = std::getenv("BTGA_SKY_LOG") != nullptr;
        const uint32_t state = word(rdram, kPlayState);
        if (state != 3 && state != 5 && state != 7) {
            return;
        }
        std::vector<Command> commands = walk(rdram, root);
        if (commands.empty()) {
            return;
        }
        // The sky's colour: the level's fog colour, else the frame clear's.
        bool have_colour = false;
        Rgb horizon{};
        for (size_t i = 0; i < commands.size() && !have_colour; i++) {
            if ((commands[i].w0 >> 24) == 0xF8) { // G_SETFOGCOLOR
                horizon = from_rgba8888(commands[i].w1);
                have_colour = true;
            }
        }
        for (size_t i = 0; i + 1 < commands.size() && !have_colour; i++) {
            if (commands[i].w0 == 0xF7000000u && commands[i + 1].w0 == 0xF64FC3BCu) { // the frame clear
                horizon = from_rgba5551(commands[i].w1 >> 16);
                have_colour = true;
            }
        }
        if (!have_colour) {
            return;
        }
        // Each view's first perspective projection load. One the renderer
        // meets twice (a list called more than once) is left alone: the
        // dome would cover what was drawn before it the second time.
        // A frame that sets its views' viewports draws the sky only under
        // one of them (not, say, for something drawn before the first).
        const bool has_views = std::any_of(commands.begin(), commands.end(), is_viewport_call);
        std::vector<uint32_t> views_done;
        uint32_t view = 0; // the viewport list last called (0 none yet)
        std::vector<std::pair<size_t, Eye>> found;
        for (size_t i = 0; i < commands.size(); i++) {
            const Command& c = commands[i];
            if (is_viewport_call(c)) {
                view = c.w1;
                continue;
            }
            if (!is_projection_load(c) || (has_views && view == 0) ||
                std::find(views_done.begin(), views_done.end(), view) != views_done.end()) {
                continue;
            }
            Eye eye{};
            if (!find_eye(rdram, c.target, eye)) {
                continue; // orthographic (2D), or not one we can read
            }
            views_done.push_back(view);
            found.emplace_back(i, eye);
        }
        int written = 0;
        if (!found.empty() && (int)found.size() <= kMaxViews) {
            write_vertices(rdram, horizon);
            for (const auto& [i, eye] : found) {
                const Command& c = commands[i];
                const bool once = std::count_if(commands.begin(), commands.end(), [&](const Command& o) { return o.address == c.address; }) == 1;
                if (!once) {
                    continue;
                }
                const uint32_t list = write_view_list(rdram, written, c, eye);
                if (list != 0) {
                    set_command(rdram, c.address, 0xDE000000u, list); // G_DL, call
                    written++;
                }
            }
        }
        if (log && logged_frames < 30) {
            logged_frames++;
            std::fprintf(stderr, "[SKY] state %u, %zu commands, colour %.0f,%.0f,%.0f, %zu views found, %d drawn",
                state, commands.size(), horizon.r, horizon.g, horizon.b, found.size(), written);
            for (const auto& [i, eye] : found) {
                std::fprintf(stderr, " | eye %.0f,%.0f,%.0f far %.0f", eye.x, eye.y, eye.z, eye.far_distance);
            }
            std::fprintf(stderr, "\n");
            std::fflush(stderr);
        }
    }

    // The renderer, each display list seen first.
    class SkyContext : public ultramodern::renderer::RendererContext {
    public:
        explicit SkyContext(std::unique_ptr<ultramodern::renderer::RendererContext> inner) : inner(std::move(inner)) {}
        bool valid() override { return inner->valid(); }
        ultramodern::renderer::SetupResult get_setup_result() const override { return inner->get_setup_result(); }
        ultramodern::renderer::GraphicsApi get_chosen_api() const override { return inner->get_chosen_api(); }
        bool update_config(const ultramodern::renderer::GraphicsConfig& old_config, const ultramodern::renderer::GraphicsConfig& new_config) override {
            return inner->update_config(old_config, new_config);
        }
        void enable_instant_present() override { inner->enable_instant_present(); }
        void send_dl(const OSTask* task) override {
            uint8_t* rdram = sky_rdram;
            // Off in netplay: every player sees the game's own sky.
            if (rdram != nullptr && sky_mode.load(std::memory_order_relaxed) == 1 && !btga::netplay::session_active() &&
                !btga::netplay::deterministic()) {
                add_sky(rdram, (uint32_t)task->t.data_ptr);
            }
            inner->send_dl(task);
            // Back as the game left them, newest change first.
            for (auto it = changed.rbegin(); it != changed.rend(); ++it) {
                put(rdram, it->first, (uint32_t)(it->second >> 32));
                put(rdram, it->first + 4, (uint32_t)it->second);
            }
            changed.clear();
        }
        void send_dummy_workload(uint32_t fb_address) override { inner->send_dummy_workload(fb_address); }
        void update_screen() override { inner->update_screen(); }
        void shutdown() override { inner->shutdown(); }
        uint32_t get_display_framerate() const override { return inner->get_display_framerate(); }
        float get_resolution_scale() const override { return inner->get_resolution_scale(); }
    private:
        std::unique_ptr<ultramodern::renderer::RendererContext> inner;
    };
}

void btga::set_sky_mode(int mode) {
    sky_mode.store(mode, std::memory_order_relaxed);
}

std::unique_ptr<ultramodern::renderer::RendererContext> btga::wrap_sky_renderer(
    uint8_t* rdram, std::unique_ptr<ultramodern::renderer::RendererContext> inner) {
    sky_rdram = rdram;
    return std::make_unique<SkyContext>(std::move(inner));
}
