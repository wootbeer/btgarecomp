// Sky (Graphics tab, src/main/sky_config.cpp): Original, the game's plain
// sky colour; Simple, a soft gradient made here (the level's own sky colour
// at the horizon, a little deeper overhead); or Custom Image, the player's
// own panorama on the same dome, through RT64's texture replacement (see
// sky_texture_hash()). Off in netplay, where every player's picture is the
// game's own.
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
// 0x80CC0000, the runtime's dummy framebuffer starts at 0x80E00000), outside
// netplay's memory check (which ends at 0x80C00000).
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

#if defined(_MSC_VER)
#include <intrin.h> // the TMEM hasher's _BitScanForward64
#endif
#include "xxHash/xxh3.h"
#include "shared/rt64_f3d_defines.h"
#include "common/rt64_load_types.h"
#include "common/rt64_tmem_hasher.h"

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
        uint32_t target; // w1 with its segment resolved (G_MTX, G_SETTIMG)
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
            commands.push_back({ address, w0, w1, (op == 0xDA || op == 0xFD) ? k0(resolve(w1)) : 0 });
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
    // Each ring has a vertex more than it has segments, the last one where
    // the first is, so a picture's left and right edges meet there.
    constexpr int kSegments = 32;
    constexpr float kRingDegrees[] = { -90.0f, -60.0f, -30.0f, -15.0f, -5.0f, 0.0f, 5.0f, 10.0f, 15.0f, 22.5f, 30.0f,
        40.0f, 50.0f, 60.0f, 70.0f, 80.0f, 90.0f };
    constexpr int kRings = sizeof(kRingDegrees) / sizeof(kRingDegrees[0]);
    constexpr int kRingVertices = kSegments + 1;
    constexpr int kChunk = 15; // segments drawn a vertex load: 2 x 16 vertices
    constexpr double kUnit = 1000.0; // the vertices' radius
    constexpr double kPi = 3.14159265358979;

    constexpr uint32_t kSkyArea = 0x80D00000;
    constexpr uint32_t kVertices = kSkyArea;            // kRings * kRingVertices * 16 bytes
    constexpr uint32_t kTexture = kSkyArea + 0x3000;    // the custom image's stand-in, kTextureBytes
    constexpr uint32_t kViewLists = kSkyArea + 0x4000;  // one a view
    constexpr uint32_t kViewListSize = 0x2000;
    constexpr uint32_t kViewMatrix = 0x1FC0;            // within a view's list
    constexpr int kMaxViews = 4;
    static_assert(kRings * kRingVertices * 16 <= 0x3000, "the dome's vertices overlap the texture");

    // The custom image's stand-in: a 32 x 32 RGBA16 texture, every byte
    // kTextureByte. RT64 replaces it with the player's picture (a texture
    // pack of ours: its hash, sky_texture_hash(), in sky/rt64.json). All its
    // bytes alike, it's the same in TMEM however a load orders them, so its
    // hash is known before the game draws it. Shown as it is (a sky blue,
    // 58,132,247) if the picture didn't load.
    constexpr int kTextureSize = 32;
    constexpr uint32_t kTextureBytes = kTextureSize * kTextureSize * 2;
    constexpr uint8_t kTextureByte = 0x3C;
    constexpr uint16_t kTextureLine = kTextureSize * 2 / 8; // in 64-bit words

    struct Rgb {
        double r, g, b;
    };

    void write_vertices(uint8_t* rdram, Rgb horizon, bool textured) {
        // A little deeper and bluer overhead.
        const Rgb zenith = { horizon.r * 0.82, horizon.g * 0.87, horizon.b * 0.95 + (255.0 - horizon.b) * 0.05 };
        uint32_t at = kVertices;
        for (int ring = 0; ring < kRings; ring++) {
            const double degrees = kRingDegrees[ring];
            const double elevation = degrees * kPi / 180.0;
            const double t = elevation > 0.0 ? std::pow(std::sin(elevation), 0.7) : 0.0;
            const auto channel = [t](double h, double z) { return (uint32_t)std::clamp(std::lround(h + (z - h) * t), 0L, 255L); };
            const uint32_t rgba = textured ? 0xFFFFFFFFu : (channel(horizon.r, zenith.r) << 24) | (channel(horizon.g, zenith.g) << 16) |
                (channel(horizon.b, zenith.b) << 8) | 0xFF;
            // A panorama: left to right all the way round, top to bottom
            // straight up to straight down (texture coordinates s10.5).
            const int16_t tc = (int16_t)std::lround((90.0 - degrees) / 180.0 * kTextureSize * 32.0);
            for (int s = 0; s < kRingVertices; s++) {
                const double around = s * 2.0 * kPi / kSegments;
                const int16_t x = (int16_t)std::lround(kUnit * std::cos(elevation) * std::cos(around));
                const int16_t y = (int16_t)std::lround(kUnit * std::sin(elevation));
                const int16_t z = (int16_t)std::lround(kUnit * std::cos(elevation) * std::sin(around));
                const int16_t sc = (int16_t)(s * kTextureSize * 32 / kSegments);
                put(rdram, at, ((uint32_t)(uint16_t)x << 16) | (uint16_t)y);
                put(rdram, at + 4, (uint32_t)(uint16_t)z << 16);
                put(rdram, at + 8, ((uint32_t)(uint16_t)sc << 16) | (uint16_t)tc);
                put(rdram, at + 12, rgba);
                at += 16;
            }
        }
        if (textured) {
            const uint32_t word4 = kTextureByte * 0x01010101u;
            for (uint32_t i = 0; i < kTextureBytes; i += 4) {
                put(rdram, kTexture + i, word4);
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

    // gDPSetCombineLERP with both cycles the same.
    constexpr uint64_t combine(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t aa, uint32_t ab, uint32_t ac, uint32_t ad) {
        const uint32_t w0 = 0xFC000000u | (a & 0xF) << 20 | (c & 0x1F) << 15 | (aa & 7) << 12 | (ac & 7) << 9 | (a & 0xF) << 5 | (c & 0x1F);
        const uint32_t w1 = (b & 0xF) << 28 | (b & 0xF) << 24 | (aa & 7) << 21 | (ac & 7) << 18 | (d & 7) << 15 | (ab & 7) << 12 |
            (ad & 7) << 9 | (d & 7) << 6 | (ab & 7) << 3 | (ad & 7);
        return (uint64_t)w0 << 32 | w1;
    }
    constexpr uint32_t kCC0 = 31, kCCShade = 4, kCCTexel0 = 1, kAC0 = 7, kAC1 = 6, kACShade = 4;
    constexpr uint64_t kCombineShade = combine(kCC0, kCC0, kCC0, kCCShade, kAC0, kAC0, kAC0, kACShade);   // G_CC_SHADE
    constexpr uint64_t kCombineTexture = combine(kCC0, kCC0, kCC0, kCCTexel0, kAC0, kAC0, kAC0, kAC1);  // texture, opaque
    static_assert(kCombineShade == 0xFCFFFFFFFFFE793Cull, "G_CC_SHADE");

    // View `view`'s list: the game's projection load `original`, then the
    // dome around `eye`; for a textured one, `restore` after it (the texture
    // state as the game had it, texture_state()). Its address, or 0.
    uint32_t write_view_list(uint8_t* rdram, int view, const Command& original, const Eye& eye, bool textured,
        const std::vector<uint64_t>& restore) {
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
        // gDPSetOtherMode: one cycle, perspective, bilinear, no dithering;
        // G_RM_OPA_SURF, G_RM_OPA_SURF2 (opaque, no depth compare or update).
        ok = ok && out.cmd(0xEF000000 | 0x00082CF0u, 0x0F0A4000u);
        if (textured) {
            const uint64_t cc = kCombineTexture;
            ok = ok && out.cmd((uint32_t)(cc >> 32), (uint32_t)cc);
            ok = ok && out.cmd(0xD7000002, 0xFFFFFFFF);        // gSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON)
            // gDPLoadTextureBlock(kTexture, G_IM_FMT_RGBA, G_IM_SIZ_16b, 32, 32, 0,
            // G_TX_WRAP, G_TX_CLAMP, 5, 0, ...): round the sky it wraps, top to bottom not.
            ok = ok && out.cmd(0xFD100000, phys(kTexture));    // gDPSetTextureImage
            ok = ok && out.cmd(0xF5100000, 0x07080050);        // gDPSetTile(G_TX_LOADTILE)
            ok = ok && out.cmd(0xE6000000, 0);                 // gDPLoadSync
            ok = ok && out.cmd(0xF3000000, 0x07000000 | (kTextureSize * kTextureSize - 1) << 12 |
                ((2048 + kTextureLine - 1) / kTextureLine));   // gDPLoadBlock
            ok = ok && out.cmd(0xE7000000, 0);                 // gDPPipeSync
            ok = ok && out.cmd(0xF5100000 | (uint32_t)kTextureLine << 9, 0x00080050); // gDPSetTile(G_TX_RENDERTILE)
            ok = ok && out.cmd(0xF2000000, (uint32_t)(kTextureSize - 1) * 4 << 12 | (uint32_t)(kTextureSize - 1) * 4); // gDPSetTileSize
        }
        else {
            ok = ok && out.cmd((uint32_t)(kCombineShade >> 32), (uint32_t)kCombineShade);
        }
        // gEXMatrixGroupNoInterpolate(G_EX_PUSH, G_MTX_MODELVIEW, G_EX_EDIT_NONE):
        // the dome only follows the camera, whose turning RT64 smooths anyway.
        ok = ok && out.cmd(0x6400000C, 0);
        ok = ok && out.cmd(0x1, 0);
        ok = ok && out.cmd(0xDA380002, phys(matrix));          // gSPMatrix(G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_PUSH)
        for (int ring = 0; ring + 1 < kRings && ok; ring++) {
            for (int s0 = 0; s0 < kSegments && ok; s0 += kChunk) {
                const uint32_t k = (uint32_t)std::min(kChunk, kSegments - s0);
                const uint32_t lower = kVertices + (uint32_t)(ring * kRingVertices + s0) * 16;
                const uint32_t upper = lower + kRingVertices * 16;
                const uint32_t n = k + 1;
                ok = ok && out.cmd(0x01000000 | n << 12 | (0 + n) << 1, phys(lower));  // gSPVertex(lower, n, 0)
                ok = ok && out.cmd(0x01000000 | n << 12 | (n + n) << 1, phys(upper));  // gSPVertex(upper, n, n)
                for (uint32_t j = 0; j < k && ok; j++) {
                    const uint32_t a0 = j, a1 = j + 1, b0 = n + j, b1 = n + j + 1;
                    ok = out.cmd(0x06000000 | (a0 * 2) << 16 | (a1 * 2) << 8 | (b1 * 2),   // gSP2Triangles
                        (a0 * 2) << 16 | (b1 * 2) << 8 | (b0 * 2));
                }
            }
        }
        ok = ok && out.cmd(0xD8380002, 64);                    // gSPPopMatrix(G_MTX_MODELVIEW)
        ok = ok && out.cmd(0x6400000D, 1);                     // gEXPopMatrixGroup(G_MTX_MODELVIEW)
        ok = ok && out.cmd(0xE7000000, 0);                     // gDPPipeSync
        if (textured) {
            for (uint64_t c : restore) {
                ok = ok && out.cmd((uint32_t)(c >> 32), (uint32_t)c);
            }
        }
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

    // The texture state a textured dome changes, as the game had it before
    // command `at`, as commands to put it back:
    // - TMEM: the dome's picture fills its first 2 KB, and the game can draw
    //   with a texture it loaded before the projection (round 236: a
    //   ground texture came out as the custom sky). The game's own last loads
    //   into those 2 KB are done again, in their order, each with the image
    //   and load tile it had: then every byte holds what it held.
    // - the tiles those loads and the dome set (descriptor and size), the
    //   texture image, and G_TEXTURE (the frame's last one if none came
    //   before; off if it has none).
    std::vector<uint64_t> texture_state(const std::vector<Command>& commands, size_t at) {
        std::vector<uint64_t> state;
        const auto op = [](const Command& c) { return c.w0 >> 24; };
        const auto tile_of = [](const Command& c) { return (c.w1 >> 24) & 7; };
        const auto as_word = [](const Command& c) { return (uint64_t)c.w0 << 32 | c.w1; };
        auto last_before = [&](size_t end, auto match) -> const Command* {
            for (size_t i = end; i-- > 0;) {
                if (match(commands[i])) {
                    return &commands[i];
                }
            }
            return nullptr;
        };
        auto tile_descriptor = [&](size_t end, uint32_t tile) {
            return last_before(end, [&](const Command& c) { return op(c) == 0xF5 && tile_of(c) == tile; });
        };

        // The game's loads that last wrote each of the dome's 256 TMEM words.
        constexpr uint32_t kDomeWords = kTextureSize * kTextureSize * 2 / 8;
        constexpr size_t kMaxLoads = 32;
        bool covered[kDomeWords] = {};
        uint32_t uncovered = kDomeWords;
        std::vector<size_t> loads;
        uint32_t tiles_used = (1u << 0) | (1u << 7); // the dome's own
        for (size_t i = at; i-- > 0 && uncovered > 0 && loads.size() < kMaxLoads;) {
            const Command& c = commands[i];
            const uint32_t o = op(c);
            if (o != 0xF3 && o != 0xF4 && o != 0xF0) {
                continue;
            }
            const Command* descriptor = tile_descriptor(i, tile_of(c));
            if (descriptor == nullptr) {
                continue;
            }
            const uint32_t tmem = descriptor->w0 & 0x1FF;            // in 8-byte words
            const uint32_t line = (descriptor->w0 >> 9) & 0x1FF;
            const uint32_t siz = (descriptor->w0 >> 19) & 3;
            uint32_t words = 0;
            if (o == 0xF3) {        // LoadBlock: lrs + 1 texels (32-bit ones half in each TMEM half)
                const uint32_t texels = ((c.w1 >> 12) & 0xFFF) + 1;
                words = (((siz == 3) ? texels * 2 : (texels << siz >> 1)) + 7) / 8;
            }
            else if (o == 0xF4) {   // LoadTile: rows of `line` words
                const uint32_t ult = (c.w0 & 0xFFF) >> 2, lrt = (c.w1 & 0xFFF) >> 2;
                words = (lrt >= ult ? lrt - ult + 1 : 0) * line;
            }
            else {                  // LoadTLUT: one word per entry
                words = ((c.w1 >> 14) & 0x3FF) + 1;
            }
            bool needed = false;
            for (uint32_t w = tmem; w < tmem + words && w < kDomeWords; w++) {
                if (!covered[w]) {
                    covered[w] = true;
                    uncovered--;
                    needed = true;
                }
            }
            if (needed) {
                loads.push_back(i);
                tiles_used |= 1u << tile_of(c);
            }
        }
        for (size_t n = loads.size(); n-- > 0;) {
            const size_t i = loads[n];
            const Command* image = last_before(i, [&](const Command& c) { return op(c) == 0xFD; });
            const Command* descriptor = tile_descriptor(i, tile_of(commands[i]));
            if (image == nullptr || descriptor == nullptr) {
                continue;
            }
            // The image as it was then (its segment may have moved since).
            state.push_back((uint64_t)image->w0 << 32 | (image->target & 0x1FFFFFFFu));
            state.push_back(as_word(*descriptor));
            state.push_back(0xE600000000000000ull);                 // gDPLoadSync
            state.push_back(as_word(commands[i]));
        }
        state.push_back(0xE700000000000000ull);                     // gDPPipeSync

        for (uint32_t tile = 0; tile < 8; tile++) {
            if ((tiles_used & (1u << tile)) == 0) {
                continue;
            }
            if (const Command* descriptor = tile_descriptor(at, tile)) {
                state.push_back(as_word(*descriptor));
            }
            // Its size as last set: by G_SETTILESIZE, or by a LoadTile
            // (the same fields). A LoadBlock's was set again above if it
            // mattered for TMEM, and is no render tile's.
            const Command* size = last_before(at, [&](const Command& c) {
                return (op(c) == 0xF2 || op(c) == 0xF4) && tile_of(c) == tile;
            });
            if (size != nullptr) {
                state.push_back((uint64_t)((size->w0 & 0x00FFFFFFu) | 0xF2000000u) << 32 | size->w1);
            }
        }
        if (const Command* image = last_before(at, [&](const Command& c) { return op(c) == 0xFD; })) {
            state.push_back(as_word(*image));
        }
        const Command* texture = last_before(at, [&](const Command& c) { return op(c) == 0xD7; });
        if (texture == nullptr) {
            texture = last_before(commands.size(), [&](const Command& c) { return op(c) == 0xD7; });
        }
        state.push_back(texture != nullptr ? as_word(*texture) : 0xD700000000000000ull);
        return state;
    }

    void add_sky(uint8_t* rdram, uint32_t root, bool textured) {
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
            write_vertices(rdram, horizon, textured);
            for (const auto& [i, eye] : found) {
                const Command& c = commands[i];
                const bool once = std::count_if(commands.begin(), commands.end(), [&](const Command& o) { return o.address == c.address; }) == 1;
                if (!once) {
                    continue;
                }
                const uint32_t list = write_view_list(rdram, written, c, eye, textured, texture_state(commands, i));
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
            if (rdram != nullptr) {
                btga::flicker_log_frame(rdram, (uint32_t)task->t.data_ptr); // the game's frame, before the sky
            }
            const int mode = sky_mode.load(std::memory_order_relaxed);
            if (rdram != nullptr && mode != 0 && !btga::netplay::session_active() && !btga::netplay::deterministic()) {
                add_sky(rdram, (uint32_t)task->t.data_ptr, mode == 2);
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

bool btga::view_camera(uint8_t* rdram, uint32_t mtx, double* eye_xyz) {
    Eye eye{};
    if (!find_eye(rdram, mtx, eye)) {
        return false;
    }
    eye_xyz[0] = eye.x;
    eye_xyz[1] = eye.y;
    eye_xyz[2] = eye.z;
    return true;
}

void btga::set_sky_mode(int mode) {
    sky_mode.store(mode, std::memory_order_relaxed);
}

// RT64's hash of the custom image's stand-in, as its texture cache computes
// it for the dome's render tile (RT64::TextureManager::uploadTexture): TMEM
// as the load leaves it (every byte kTextureByte), the tile, 32 x 32, no TLUT.
uint64_t btga::sky_texture_hash() {
    std::vector<uint8_t> tmem(4096, kTextureByte);
    RT64::LoadTile tile{};
    tile.fmt = G_IM_FMT_RGBA;
    tile.siz = G_IM_SIZ_16b;
    tile.line = kTextureLine;
    tile.tmem = 0;
    tile.cms = 0; // wrap
    tile.cmt = G_TX_CLAMP;
    tile.masks = 5;
    tile.maskt = 0;
    tile.lrs = (kTextureSize - 1) * 4;
    tile.lrt = (kTextureSize - 1) * 4;
    return RT64::TMEMHasher::hash(tmem.data(), tile, kTextureSize, kTextureSize, 0, RT64::TMEMHasher::CurrentHashVersion);
}

uint32_t btga::sky_texture_hash_version() {
    return RT64::TMEMHasher::CurrentHashVersion;
}

std::unique_ptr<ultramodern::renderer::RendererContext> btga::wrap_sky_renderer(
    uint8_t* rdram, std::unique_ptr<ultramodern::renderer::RendererContext> inner) {
    sky_rdram = rdram;
    return std::make_unique<SkyContext>(std::move(inner));
}
