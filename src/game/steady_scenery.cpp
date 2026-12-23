// Steady Distant Scenery (Graphics tab, on by default since round 219; round 218).
//
// The map objects (buildings, walls, fences) are drawn per view by
// func_800AF978, and only those the game finds visible: each object's ground
// rectangle, within the draw distance, is clipped to the view
// (func_800AB980 -> func_800AAEA0) and written into a coarse occlusion
// buffer at 0x80237180 (func_800AAC14: per view 3 rows of 100 columns, each
// the nearest depth and its object), and func_800ABE6C lists the objects
// nearest in at least one column. A distant building can win a column on
// one frame and lose it on the next, and is then missing for a frame: round
// 217 counted such one-frame gaps while driving mission 1 (a few in three
// minutes at Original, 13-19 at Very Far).
//
// Most of the scenery isn't drawn through that list but through the loop
// after it, which runs each object (with its per-view bit at +0x4D set)
// through func_800AC538, a test of its rectangle against this view; round
// 218 caught 38 objects in three minutes (mission 1, Very Far) failing it for
// exactly one frame between two passes, the rest of the gaps.
//
// The N64 needed these tests to keep its frame time; a PC doesn't. With the
// option on, an object the list had, or that passed the test, in the last
// kHold frames for this view is kept when it drops out, so a one-frame loss
// no longer blinks. Kept objects are drawn like any other (depth testing hides
// what's really behind something); one that has left the view for good is
// drawn kHold frames longer, off screen. Still left: objects that pick their
// detail level by distance and whose farthest level is empty can vanish while
// the camera's distance wobbles around that threshold (a few in three
// minutes).
//
// Round 239 (issue 7, "a building shows its destroyed state for a frame or
// two"): func_800AC538's test is a clip of the object's rectangle to the view
// (func_800AAEA0) and then an occlusion test against that same coarse buffer
// (func_800ABF38). The occlusion part failed for runs of up to three frames
// at a time, longer than the hold then (2), and a building with a base drawn
// by something else at its place (London - Parliament: 27 of 30 lists gone,
// 3 left) looked wrecked for those frames. With the option on the occlusion
// part is skipped (every object in view and range is drawn; depth testing
// hides what's behind), and the hold is 4 frames for the clip, which can
// flap at the edge of the view. Drawing everything in range stays inside the
// game's per-frame limits: Map Edge at London - Parliament peaked at 2995
// draw items (room for 0x2000 above Original, draw_limits.cpp) and 166
// display lists (the queue takes 300); Original peaked at 910 items (the
// game's 2288).
//
// Round 240: the occluders (flag 0x80 at +0x4E: the big buildings, which
// func_800AB980 writes into the coarse buffer) are drawn only from the list,
// so only while nearest in one of its 300 columns; the per-object loop skips
// them. Something near the camera taking a few columns took out a narrow
// wedge of everything behind it (the owner's log at Map Edge: 8 to 43
// objects at once, a dozen times in two minutes), and a building listed only
// now and then outlived the hold. With the option on, an occluder that isn't
// in this frame's list (the game's or held) goes through the loop's test like
// any other object. Peaks with it at Parliament: 3313 items at Map Edge, 1446
// at Original (the game's 2288).
//
// The list changes what the drawing code writes to game memory (type-2
// objects set a per-view bit at +0x4D, the draw item pool), so in netplay the
// host's setting is everyone's (src/netplay/settings.cpp); the history below
// is built from the game's own lists only, the same on every PC.
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

#include "recomp.h"

#include "btga_config.h"
#include "btga_netplay.h"

namespace {
    std::atomic<bool> steady_setting{ true };

    constexpr uint32_t kHold = 4;      // frames an object stays after it drops out
    constexpr uint32_t kListMax = 256; // func_800AF978's list at sp+0x28: 0x400 bytes
    constexpr uint32_t kViews = 4;

    // Per view: the frame each object index was last listed by the game.
    struct ViewHistory {
        uint32_t frame = 0;
        uint32_t objects = 0; // the level's object count when the history was made
        std::vector<uint32_t> last_listed;  // by the occlusion list
        std::vector<uint32_t> last_passed;  // func_800AC538's test
        std::vector<uint32_t> in_list;      // the frame it was last in the list (the game's or held)
        std::vector<uint32_t> bit_cleared;  // objects whose view bit this pass's first loop cleared
    };
    std::array<ViewHistory, kViews> history;
}

void btga::set_steady_scenery(bool on) {
    steady_setting.store(on);
}

bool btga::steady_scenery_setting() {
    return steady_setting.load();
}

bool btga::steady_scenery() {
    return btga::netplay::steady_scenery(steady_setting.load());
}

// func_800AF978 before 0x800AFAE0, right after func_800ABE6C returned: $v0 is
// how many objects it listed at $sp+0x28, $s4 the view, and the view's map
// record (0x464($sp)) holds the object count at +0x10.
extern "C" void btga_scenery_visible_list(uint8_t* rdram, recomp_context* ctx) {
    const uint32_t view = (uint32_t)ctx->r20;
    if (view >= kViews) {
        return;
    }
    const gpr sp = ctx->r29;
    const gpr map = (gpr)(int32_t)MEM_W(0x464, sp);
    const uint32_t objects = (uint32_t)MEM_W(0x10, map);
    uint32_t count = (uint32_t)ctx->r2;
    if (objects == 0 || objects > 0x10000 || count > kListMax) {
        return;
    }
    ViewHistory& h = history[view];
    if (h.objects != objects || h.last_listed.size() != objects) {
        // A new level (or the first frame): no history yet.
        h.objects = objects;
        h.last_listed.assign(objects, 0);
        h.last_passed.assign(objects, 0);
        h.in_list.assign(objects, 0);
        h.frame = kHold + 1;
    }
    h.frame++;
    const uint32_t base = (uint32_t)MEM_W(0x14, map);
    const bool logging = btga::flicker_logging();
    std::vector<bool> listed(objects, false);
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t index = (uint32_t)MEM_W(0x28 + 4 * i, sp);
        if (index < objects) {
            listed[index] = true;
            h.last_listed[index] = h.frame;
            h.in_list[index] = h.frame;
            if (logging) {
                btga::flicker_scenery_note(base + index * 0x50, btga::kFlickerListed);
            }
        }
    }
    if (!btga::steady_scenery()) {
        return;
    }
    for (uint32_t index = 0; index < objects && count < kListMax; index++) {
        if (!listed[index] && h.last_listed[index] != 0 && h.frame - h.last_listed[index] <= kHold) {
            MEM_W(0x28 + 4 * count, sp) = (int32_t)index;
            count++;
            h.in_list[index] = h.frame;
            if (logging) {
                btga::flicker_scenery_note(base + index * 0x50, btga::kFlickerListHeld);
            }
        }
    }
    ctx->r2 = (gpr)(int32_t)count;
}

// func_800AF978 before 0x800AF9EC, once $s4 holds the view: a new pass.
extern "C" void btga_scenery_pass_begin(uint8_t* rdram, recomp_context* ctx) {
    const uint32_t view = (uint32_t)ctx->r20;
    if (view < kViews) {
        history[view].bit_cleared.clear();
    }
}

// func_800AF978 before 0x800AFA84, only reached for an occluder of kind 2: the
// first loop clears its bit for this view (+0x4D), and the list sets it again.
// Kind 2 objects aren't drawn here but by their own entity's draw function
// (the buildings that can be destroyed: func_800DDF04), when that bit is set.
extern "C" void btga_scenery_bit_cleared(uint8_t* rdram, recomp_context* ctx) {
    const uint32_t view = (uint32_t)ctx->r20;
    if (view < kViews && btga::steady_scenery()) {
        history[view].bit_cleared.push_back((uint32_t)ctx->r16);
    }
}

// func_800AF978 before 0x800AFD60 `beq $v0, $zero`: $v0 is the object's flag
// 0x80 (+0x4E), which the per-object loop skips (in the common case): those
// are the occluders, drawn only from the list above. With the option on, one
// that isn't in this frame's list goes through the loop's test like any
// other object (round 240); one in the list is still left to it. A kind 2
// object also gets back the view bit the first loop cleared, or the loop would
// skip it right after this (round 241); the test clears and sets it again.
extern "C" void btga_scenery_occluder_skip(uint8_t* rdram, recomp_context* ctx) {
    if (ctx->r2 == 0 || !btga::steady_scenery()) {
        return;
    }
    const uint32_t view = (uint32_t)ctx->r20;
    if (view >= kViews) {
        return;
    }
    const ViewHistory& h = history[view];
    const gpr map = (gpr)(int32_t)MEM_W(0x464, ctx->r29);
    const uint32_t base = (uint32_t)MEM_W(0x14, map);
    const uint32_t object = (uint32_t)ctx->r16;
    if (object < base || (object - base) % 0x50 != 0) {
        return;
    }
    const uint32_t index = (object - base) / 0x50;
    if (index >= h.in_list.size() || h.in_list[index] == h.frame) {
        return;
    }
    ctx->r2 = 0;
    if (std::binary_search(h.bit_cleared.begin(), h.bit_cleared.end(), object)) {
        MEM_B(0x4D, ctx->r16) = (int8_t)(MEM_BU(0x4D, ctx->r16) | (1u << (view + 4)));
    }
}

// func_800AF978 before 0x800AFDE4: $v0 is func_800AC538's answer for the
// object in $s0 (this view's test against the object's rectangle, run after
// its per-view bit at +0x4D), 0 to skip it. Most of the scenery is drawn
// through this loop rather than the list above.
extern "C" void btga_scenery_object_test(uint8_t* rdram, recomp_context* ctx) {
    const uint32_t view = (uint32_t)ctx->r20;
    if (view >= kViews) {
        return;
    }
    ViewHistory& h = history[view];
    const gpr map = (gpr)(int32_t)MEM_W(0x464, ctx->r29);
    const uint32_t base = (uint32_t)MEM_W(0x14, map);
    const uint32_t object = (uint32_t)ctx->r16;
    if (object < base || (object - base) % 0x50 != 0) {
        return;
    }
    const uint32_t index = (object - base) / 0x50;
    if (index >= h.last_passed.size()) {
        return;
    }
    if (ctx->r2 != 0) {
        h.last_passed[index] = h.frame;
        btga::flicker_scenery_note(object, btga::kFlickerPassed);
    }
    else if (btga::steady_scenery() && h.last_passed[index] != 0 && h.frame - h.last_passed[index] <= kHold) {
        ctx->r2 = 1;
        btga::flicker_scenery_note(object, btga::kFlickerHeld);
    }
}

// func_800ABF38's entry (round 239): the occlusion part of func_800AC538's
// test, whether the object's columns in the coarse depth buffer are all
// nearer than it. With the option on it answers "not hidden" ($v0 = 1) at
// once; returns 1 when the game's own code is to be skipped. It only reads
// memory, and func_800AC538 is its only caller outside itself.
extern "C" int btga_scenery_skip_occlusion(uint8_t* rdram, recomp_context* ctx) {
    if (!btga::steady_scenery()) {
        return 0;
    }
    ctx->r2 = 1;
    return 1;
}
