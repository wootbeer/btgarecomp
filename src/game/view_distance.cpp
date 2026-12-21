// Fog and Draw Distance on the Graphics tab (round 158). Both default to the
// game's own behaviour.
//
// Fog: every frame func_8007A250 sets the fog with one
// G_MOVEWORD G_MW_FOG, 0x64009D00 = gSPFogPosition(995, 1000): multiplier
// 25600, offset -25344, so geometry fades into the fog colour over the last
// 0.5% of the depth range, ending at the far plane. With the fog off, the
// word becomes multiplier 0, offset 0: every vertex's fog factor is 0 and
// nothing is blended toward the fog colour. Nothing else writes the fog
// position (checked: 0x8007A674 is the game's only G_MW_FOG).
//
// Draw distance: the int at 0x8023A060 is how far objects are drawn (the
// map-object drawer culls against it, round 110) and sets the far plane, so
// the fog's position too. func_8009AE38 resets it at every scene start to
// 3400 / 2866 / 1800 by screen layout (0x8009AF4C), and the frame-rate
// governor func_80099FE8 then adds 50 a second while it's under 5000, or
// takes 50 off while the game runs under 20 fps. Campaign camera scripts set
// it too (func_800D25E0): a shot's own value (0x800D289C), and 5000 when the
// script ends (0x800D28B0), so a mission's camera sequence used to undo Far
// (round 160; Tank Wars and mission 1 have none). Far triples all three
// stores and Very Far multiplies them by 6; Map Edge sets them all to
// kMaxDrawDistance (round 161). The governor leaves anything over 5000 alone
// on a PC.
//
// The ceiling: the scenery cull (func_800AF978 -> func_800AB980) and
// func_800E2F9C / func_800E3460 square the draw distance in a 32-bit int,
// which overflows past 46,340.
//
// Gun emplacements (round 227): the turrets' range comes from the draw
// distance too. Its range checks (func_800E3460 at 0x800E36A8 and 0x800E3874;
// a third copy at 0x800E3404 is never called) are (draw distance)^2 * 0.92, a
// third of that for one kind: about 96% of the draw distance, 3400 at a
// one-player level's start growing to 5000 as the governor raises it. With
// Far and beyond they opened fire from three times as far or more (reported
// on GitHub). They're given the game's own draw distance instead: the value
// the game would have, kept beside the real one (set at the same stores,
// stepped by the governor's rule once a second: +50 under 5000, or -50 down
// to 1801 under 20 fps).
//
// The "Maximum Visibility" GameShark code doesn't do this: it patches the
// RSP graphics microcode at 0x800F9522, which RT64 doesn't run.
//
// Depth precision (round 236, GitHub issue 7): with the farther draw
// distances, faces of distant buildings can show through others a few units
// in front of them, changing as the camera moves (the likeliest cause of the
// issue's buildings flickering at a distance). The game's projections have near 16: a surface's depth (z/w) is
// about 1 - 2*near/distance, so two surfaces d units apart at distance D
// differ by about 2*near*d/D^2, while RT64 holds clip z and w as 32-bit
// floats (about 6e-8 of their size), and so does its depth buffer: at 20,000
// units surfaces a unit or two apart can no longer be told apart (about 3 at
// 30,000, 6 at 40,000), and as the camera moves, the rounding picks one or
// the other. On the N64 nothing was drawn that far. The near plane is the
// lever (precision grows with it), so with Draw Distance above Original the
// scene's perspective projections (guPerspectiveF with the draw distance as
// its far plane, past 5000) get near * sqrt(far / 5000), at most 3 times the
// game's: with the game's 16 and a one-player level's 3400, about 23 at Far
// (10,200), 32 at Very Far (20,400) and 48 at Map Edge (45,000). Geometry
// closer to the camera than that is cut (16 on the N64).
// The fog (which the N64 computes from z/w) is re-fitted so it stays at the
// same distances: 1 - z/w scales by the same factor k at every distance, so
// the fog's multiplier is divided by k and its offset moved to match.
// BTGA_NEAR_PLANE=<n> (testing; not in netplay) sets the near plane instead,
// at any draw distance.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "recomp.h"

#include "btga_netplay.h"
#include "btga_config.h"

namespace {
    std::atomic<bool> fog_enabled{ true };
    std::atomic<int> distance_level{ 0 };

    constexpr int32_t kMaxDrawDistance = 45000;
    constexpr uint32_t kDrawDistance = 0x8023A060;

    // The draw distance the game would have without the option (game thread
    // only), 0 before the first scene.
    int32_t game_distance = 0;

    // How much the last changed projection scaled 1 - z/w (game thread
    // only): 1 when none was changed.
    double depth_scale = 1.0;

    float float_at(uint8_t* rdram, gpr address) {
        const uint32_t bits = (uint32_t)MEM_W(0, address);
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    void set_float_at(uint8_t* rdram, gpr address, float value) {
        uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        MEM_W(0, address) = (int32_t)bits;
    }
}

void btga::set_fog_enabled(bool enabled) {
    fog_enabled.store(enabled);
}

void btga::set_draw_distance(int level) {
    distance_level.store(level);
}

int btga::draw_distance_level() {
    return btga::netplay::draw_distance(distance_level.load());
}

int btga::draw_distance_setting() {
    return distance_level.load();
}

// func_8007A250 before 0x8007A688: $v1 is the fog word about to be stored.
extern "C" void btga_fog_word(uint8_t* rdram, recomp_context* ctx) {
    if (!fog_enabled.load()) {
        ctx->r3 = 0; // gSPFogFactor(0, 0)
        return;
    }
    // Fog alpha = multiplier * z/w + offset. With 1 - z/w scaled by k, the
    // same distances get multiplier / k, offset + multiplier * (1 - 1/k).
    if (depth_scale != 1.0) {
        const uint32_t word = (uint32_t)ctx->r3;
        const double multiplier = (int16_t)(word >> 16);
        const double offset = (int16_t)(word & 0xFFFF);
        const long new_multiplier = std::lround(multiplier / depth_scale);
        const long new_offset = std::lround(offset + multiplier * (1.0 - 1.0 / depth_scale));
        if (new_multiplier >= -32768 && new_multiplier <= 32767 && new_offset >= -32768 && new_offset <= 32767) {
            ctx->r3 = (gpr)(int32_t)(((uint32_t)(uint16_t)new_multiplier << 16) | (uint16_t)new_offset);
        }
    }
}

// guPerspectiveF's entry (0x80109090): (mf, perspNorm, fovy, aspect) in
// $a0-$a3, then near, far and scale on the caller's stack at 0x10, 0x14 and
// 0x18. See "Depth precision" above.
extern "C" void btga_perspective_near(uint8_t* rdram, recomp_context* ctx) {
    const gpr sp = ctx->r29;
    const float near_plane = float_at(rdram, sp + 0x10);
    const float far_plane = float_at(rdram, sp + 0x14);
    // The scene's own views: their far plane is the draw distance (gameplay,
    // func_800A72C0 / func_800A7664; camera scripts, func_800D25E0).
    const int32_t draw_distance = (int32_t)MEM_W(0, (gpr)(int32_t)kDrawDistance);
    if (!(near_plane > 0.0f && near_plane <= 64.0f) || !(far_plane > near_plane)) {
        return;
    }
    if (std::fabs(far_plane - (float)draw_distance) > 1.0f) {
        depth_scale = 1.0; // e.g. the intro's camera (far 32767, draw distance 0)
        return;
    }
    static const char* forced = std::getenv("BTGA_NEAR_PLANE");
    double new_near = near_plane;
    if (forced != nullptr && std::atof(forced) > 0.0 && !btga::netplay::deterministic()) {
        new_near = std::atof(forced);
    }
    else if (btga::draw_distance_level() > 0 && far_plane > 5000.0f) {
        new_near = near_plane * std::min(std::sqrt(far_plane / 5000.0), 3.0);
    }
    if (!(new_near < far_plane * 0.5)) {
        new_near = near_plane;
    }
    new_near = (float)new_near; // as guPerspectiveF will get it
    // 1 - z/w = 2 * near * (far - distance) / ((far - near) * distance).
    depth_scale = new_near * (far_plane - near_plane) / (near_plane * (far_plane - new_near));
    if (new_near != near_plane) {
        set_float_at(rdram, sp + 0x10, (float)new_near);
    }
    static float logged_near = 0.0f, logged_far = 0.0f;
    if (logged_near != (float)new_near || logged_far != far_plane) {
        logged_near = (float)new_near;
        logged_far = far_plane;
        std::fprintf(stderr, "[Depth] near %.1f (game's %.1f), far %.0f, fog scale %.3f\n", new_near, near_plane, far_plane, depth_scale);
    }
}

// Before each store of the draw distance from $v0: the scene start
// (func_8009AE38, 0x8009AF4C) and the camera scripts (func_800D25E0,
// 0x800D289C and 0x800D28B0).
extern "C" void btga_scene_draw_distance(uint8_t* rdram, recomp_context* ctx) {
    int32_t distance = (int32_t)ctx->r2;
    game_distance = distance;
    switch (btga::draw_distance_level()) {
        case 1: distance *= 3; break; // Far
        case 2: distance *= 6; break; // Very Far
        case 3: distance = kMaxDrawDistance; break; // Map Edge
        default: return;
    }
    if (distance > kMaxDrawDistance) {
        distance = kMaxDrawDistance;
    }
    ctx->r2 = (gpr)distance;
}

// func_80099FE8 at L_8009A1B4: the governor's once-a-second step, $a0 the
// frames counted in the last second (the paths that skip it don't reach here).
// The same rule on the game's own draw distance.
extern "C" void btga_governor_draw_distance(uint8_t* rdram, recomp_context* ctx) {
    if (game_distance == 0) {
        return;
    }
    if ((int32_t)ctx->r4 < 20) {
        if (game_distance >= 0x709) {
            game_distance -= 50;
        }
    }
    else if (game_distance < 5000) {
        game_distance += 50;
    }
}

// Right after the turrets' range checks load the draw distance into $v0
// (func_800E3460, 0x800E36B0 and 0x800E387C): the game's own.
extern "C" void btga_turret_draw_distance(uint8_t* rdram, recomp_context* ctx) {
    if (btga::draw_distance_level() > 0 && game_distance > 0) {
        ctx->r2 = (gpr)game_distance;
    }
}
