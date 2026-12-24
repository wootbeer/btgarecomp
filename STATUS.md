# Status

The project's working log: every investigation and fix, newest first, as
"rounds". PROGRESS.md has the short version of where things stand; this file
is for finding out why something is the way it is.

## Overview (as of round 245)

**Where it stands.** The game runs from boot through the campaign
(played through mission 13 so far) and credits on Windows, with audio, saves, rumble, local multiplayer, widescreen
and higher framerates. Betas are public (0.1.0 to 0.1.13).

**How the main areas got here** (the rounds to read for each):

- **ROM layout and symbols** (rounds 1-22). The early "overlay system" was a
  wrong ROM-to-RAM mapping (fixed in round 10; there are no overlays). All
  code is in the first MB (round 17). The symbol file came from a
  splat/spimdisasm scan seeded with n64sym matches (rounds 13-14), and the
  N64Recomp config was assembled in rounds 18-22.
- **Merged functions** (rounds 39-46, 54-56, 59, 64, 70-85, 129). The scan
  merged some functions that the game calls through pointers, which fails
  at runtime with "Failed to find function at 0x...". Each was split in the
  symbol file; round 78 split every ROM-referenced boundary in one batch, and
  `tools/scan_missing_functions.py` checks for the rest.
- **Runtime compatibility** (rounds 23-24, 43, 47-53, 57-58, 60, 65-69).
  Shims for libultra internals the stock runtime doesn't provide
  (`src/game/stock_runtime_compat.cpp`), yields in the game's busy-wait
  loops (`src/main/scheduler_workaround.cpp`), and the framebuffer-wait
  freeze (round 69).
- **Windows toolchain** (rounds 25-33): clang-cl, x86 vs x64 shells; the
  results are in BUILDING.md's troubleshooting section.
- **Frontend and UI** (rounds 34-38, 61-62, 86, 111, 123, 133). Fonts and
  assets, event pumping, the per-frame UI pump as a whole-function patch
  (`patches/`), theme and icon. Since round 133 the UI font is Exo 2 and
  the icons are our own.
- **Audio** (rounds 90-93, 95, 124). The RSP audio microcode recompiled
  from the ROM, the audio library un-stubbed, stereo order, underruns, and a
  latency cap.
- **Saves, rumble, multiplayer** (round 95). Controller Pak emulation over
  `.mpk` files.
- **Rendering** (rounds 94, 97-108, 122). The game's off-by-one screen-edge
  scissor, widescreen culling, HUD anchoring and cutscene letterboxing, the
  cutscene camera's zero far plane, and distant flicker in Expand fixed in
  RT64 itself (`lib-patches/rt64/`). Optional screen filters and bloom
  (round 142). Rounds 109-121 are investigations that
  were reverted (fog, draw pools, display-list buffer), kept for the record.
- **Frame timing** (rounds 87-89, 106, 125, 127, 130-131). The game times
  motion with the clock; its frame time is snapped to whole VIs. The
  per-frame step is about 0.75 at 30 fps, where hardware ran about 20 fps
  (step ~1.1), so code that truncates it to an integer got 0. Those sites
  are fixed proportionally (`src/game/frame_dt_fix.cpp`,
  `tools/scan_frame_time_truncation.py`). Round 125's step snap was wrong
  and was reverted in round 131.
- **Cheats** (rounds 139-141). A Cheats tab with the game's own codes as
  toggles, and a Hacks tab with the community GameShark / Action Replay
  codes; the ones that change code are hooks (`src/game/cheats.cpp`).
- **Crash reporting and release** (rounds 126, 128, 133). `crash_log.txt`,
  and Windows packaging (`tools/package-windows.ps1`) with license notices
  and no build-machine paths.

**Principle.** The game stays original: fixes cover only what differs from
the N64 (timing, rendering, the runtime), not the game's look or behaviour.
Round 117's fog change was reverted for this reason.

**Notes on reading the log.** Older entries describe the project as it was
then, including theories later disproven (each is corrected in a later
round) and references to other recomp projects that were used as examples.
The sections at the very end ("Done", "Blocked", "Next steps") are the
original 2026-09-18 plan and are long out of date.

# Log

## 2026-12-24, round 245: getting 0.1.14 ready

Version 0.1.14 (`version_string`), not released: `main` and the tag wait for
the owner. The Android branch gets the same version (versionCode 6).

**Quick check of everything since 0.1.13:**
- Fixed: quitting while hosting waits two seconds at most for the router
  (round 243 set no limit on connecting to one that's gone).
- The Netplay screen says "PCs or phones".
- Tested on Linux: a joiner on the settings prompt for 14 seconds still joins
  (round 243's 10 second limit is for a silent host), a two-player level with
  both pressing buttons, no desync; quitting from the lobby and from a match
  with the router and join code server frozen (4 to 6 seconds). The Worker's
  tests pass, and the deployed one needs no update.

**Release scan:** no temporary probes; the testing switches kept are off
unless their environment variable is set (new: `BTGA_FLICKER_LOG`,
`BTGA_SKY_LOG`, `BTGA_NEAR_PLANE`). No ROM, ROM-derived or Lossless Scaling
files tracked. New lib patches since 0.1.13: N64ModernRuntime 0005 and 0006
(0002 changed), RecompFrontend 0024.

**New since 0.1.13:** Android netplay with PCs (round 233), Sky setting and
custom sky images (234 on), destructible buildings no longer flicker (to 241),
chat in the menu and the lobby fixes (243), texture packs and mods kept on
after netplay (244), DS4Windows crash fix (232), About (231).

## 2026-12-24, round 244: texture packs load; netplay keeps the mods turned on

**Owner:** check whether RT64 texture packs (.rtz) load here; snprecomp's
didn't (its commit 086ed83).

- **They didn't.** The Mods tab's installer takes .rtz, but the format was
  never registered with the mod loader ("Skipping non-mod red.rtz").
  `register_texture_packs` (main.cpp) registers it; no mod.json needed.
- **File names:** a pack without a mod.json is named after its file, now in
  UTF-8 (`lib-patches/N64ModernRuntime/0006`, snprecomp's 0003). On Windows
  the old way throws for characters outside the system's code page.
- **Netplay lost the player's mods:** a session turns every mod off without
  saving, but starting the game saves mods.json, and wrote the empty list. So
  after one online game every sound pack and mod stayed off.
  `lib-patches/N64ModernRuntime/0002` now keeps what to save. Paxdino's 0005 is
  the same patch as ours was; not checked there.
- Netplay's list of settings says texture packs are off online.

Tested on Linux with made-up packs (flat colours on the title and Game Setup
textures): listed in the Mods tab, turned off and on while running, the higher
of two wins, also after dragging either way, a Japanese file name, a code mod
(.nrm) with a hook still runs, a pack and a custom sky together. Online: packs
off, mods.json kept, back on offline. **Not tested:** Windows (the file name
crash is from reading the code), Android, the Install Mods button, a real pack
with DDS textures. The netplay build ID changes.

## 2026-12-24, round 243: chat in the menu, players who leave the lobby

**Owner:** no chat screen in the netplay menu like paxdino's; and a player who
closes their game before the start leaves the host waiting.

- **Chat panel** in the in-game menu's Netplay tab (F2), from paxdino's: the
  session's chat (200 lines), a line to type in, Enter or Send. Two changes
  from theirs: the lines don't shrink (past the list's height they were drawn
  over each other), and the scroll to the newest waits until it's laid out.
  Holding T no longer types its repeats.
- **Leaving the lobby:** closing the game tells the others, closes the join
  code and takes the port forward off the router (before, it stayed for hours
  and could stop another device on the network hosting). The host sees "NAME
  left."; a silent player shows "not answering..." after 3 s and can't be
  started with, and is taken off after 10 s. A joiner reading the settings is
  told if the host goes. In a started game the host sees how long until it
  goes on without a missing player (still 20 s, 60 s at the start).
- **Android:** a joiner whose app isn't in front stops answering the lobby.
- **Host screen** says if the game is in the public list, and if not, why
  (Public off, full, or the server's 3 new games per network per 10 minutes).

Tested on Linux with two copies, the Worker run locally and a pretend router:
quit at the settings prompt, frozen after accepting, host quitting, the list
limit, chat both ways, and a player killed mid-game. No desync. **Not tested:**
the Android part, more than two players, Windows. The netplay build ID
changes: everyone needs the new build to play together.

## 2026-12-23, round 242: the join code server and IPv6 players

`tools/matchmaker/worker.js` only; the game and its netplay build ID don't
change. The owner deploys it (`npx wrangler deploy`).

- **Fixed:** the limit of 3 new public games per address in 10 minutes took
  every IPv6 player for one blank address, so together they could list only
  3. It now goes by the IPv6 address's first 64 bits (one home's network).
  Joining by code wasn't affected.
- **Fixed:** an address claimed over IPv6 was passed on to the other player
  unchecked. The caller's IPv4 address can't be seen there, so it still
  can't be matched, but home, loopback, link-local, multicast and reserved
  addresses and ports below 1024 are dropped.
- **Added:** `tools/matchmaker/test.mjs` (`node tools/matchmaker/test.mjs`):
  10 checks, no network. The old worker.js fails the two for these fixes;
  the new one passes all.

## 2026-12-23, round 241: buildings that can be destroyed (issue 7)

**Owner (Windows, round 240's build, Map Edge):** a couple of buildings still
do it, but not as bad; a flicker log attached.

**Found:** the buildings that can be destroyed (object kind 2) aren't drawn by
the scenery pass but by their own entity (type 0xC, func_800DDF04), when the
view's bit in the object's +0x4D is set. The pass's first loop clears that
bit for an occluder (0x800AFA84), and only being listed set it again. Round
240 sends an unlisted occluder through the per-object loop, but that loop
skips objects whose bit is clear, so it did nothing for these: they went
missing whenever the 4-frame hold ran out just before they were listed
again. 65 of Parliament's 67 such buildings are occluders. In the owner's
log they are the 23-piece models with a pool Mtx, at places on the map's
144-unit grid (3960,3,5472 twice, one of them mid-screen); round 240 took
all of that log's whole-object drops to be off screen, which was wrong.

**Changed** (Steady Distant Scenery on; off is the game's own):
- `src/game/steady_scenery.cpp`: the pass notes the objects whose bit its
  first loop cleared, and an unlisted one gets it back before the
  per-object test, which then clears or sets it by the view and distance.
- `src/game/draw_limits.cpp`: the larger draw queue and display-list buffer
  are also used at Original with the option on. One player at Original
  reached 42648 of the game's 44512 bytes; past that, draws are dropped.

**Checked here** (Parliament, the scripted drive, about a minute each,
temporary probe comparing both ways in the same run): Map Edge, these
buildings had 4 gaps of 1-3 frames the old way and none now; Original, none
either way. Peaks: 3607 items and 159 lists at Map Edge, 1728 and 142 at
Original. Split screen not run.

**The log's model swaps** ("kept 1 of 1; only in the gap: 804DBEC8") weren't
swaps: the queue walk calls each texture group's setup list before the next
matrix load, so the log put it at the object drawn before. The log now
keeps only lists that draw triangles, and adds LOOK lines for a model drawn
with another texture, palette or colour for 1-3 frames, and LIGHTS counts.

**Ruled out here:** a palette left over from the draw before (0 of 2 million
draws); overlapping walls changing draw order (none of 121 pairs facing the
same way, 2129 frames).

## 2026-12-23, round 240: occluders drawn only while nearest (issue 7)

**Owner (Windows, round 239's build, Map Edge, with the flicker log):**
still doing it. The log had a dozen frames in two minutes where 8 to 43 map
objects went at once for a frame or two, whole buildings among them ("kept
0 of 23"). Their places, against the camera solved from each line's
distance, lie in one narrow wedge from the camera (a few degrees, out to
the draw distance). None of round 239's runs here had one.

**Found:** func_800AF978's first loop writes the objects with flag 0x80 at
+0x4E (the occluders, the big buildings) into the coarse buffer
(func_800AB980), func_800ABE6C lists the object nearest in each of its 300
columns, and the occluders are drawn from that list only: the per-object
loop skips them (0x800AFD60). So a building is drawn only while it's
nearest in some column, which round 239 left alone. Anything near the
camera that takes a few columns hides everything behind it in a wedge, and
a building listed only now and then outlives the hold (here, a building at
Parliament gone 2 frames in 11). (The list held at most 18 objects here at
Map Edge, so func_800ABE6C, which has no cap, doesn't overrun the list's
256 places.)

**Changed** (Steady Distant Scenery on; `src/game/steady_scenery.cpp`): an
occluder that isn't in this frame's list (the game's, or held) goes on
through the per-object loop, its per-view bit and func_800AC538's test (and
the hold) like any other object; one in the list is still left to the list,
so nothing is drawn twice. Peaks at Parliament: 3313 draw items at Map
Edge, 3234 at Very Far, 1446 at Original (the game's own limit there,
2288); 166 display lists at most (300).

**Flicker log:** with the log on, the scenery pass notes its decision for
each object, and a map object's line ends with them for the frame before
and the gap ("game: v0 VBHD | v0 VBF": visited, per-view bit set, held then
failed; the letters are in `src/game/flicker_log.cpp`). Passes are matched
to frames by a no-op mark the log writes into the display list at the end
of the queue walk (G_RDPPIPESYNC with 0xBE in the top byte of its second
word); without the log nothing is written. Each line also gives the
object's place on screen in the gap frame (through that view's
projection), or "behind the camera".

**Checked here** (Parliament, the scripted drive): Very Far, no object went
whole while on screen (85 went off screen or behind, all failing the view
test past the hold, which is right). Original: the ones on screen were at
the draw distance's edge in the fog (5138 against 5000, and two while the
game was still raising it from 3400 at the start), as on the N64. Before
this change a Map Edge run had 10 lines of a building out of the list past
the hold ("KV | V"); after it, none.

## 2026-12-22, round 239: buildings dropped by the game's occlusion test (issue 7)

**Owner (Windows):** a building still shows its destroyed state for a frame
or two now and then.

The owner supplied the ROM for this round, so the game ran here: Linux,
Xvfb, Mesa's software Vulkan (lavapipe), a scripted pad, Very Far, the
flicker log from round 238, and temporary probes in func_800AF978 (each
object's visit, per-view bit, func_800AC538's answer and the calls inside
it, the queue calls and their results). The ROM, the generated code and
the probes are not committed.

**Found:** func_800AC538, the per-object test of the scenery loop, is a
clip of the object's rectangle to the view (func_800AAEA0) and then an
occlusion test (func_800ABF38) against the coarse depth buffer that round
218 describes. That occlusion test failed for runs of one to three frames
at a time on objects in plain view, and round 219's hold (2 frames) didn't
cover the three-frame runs. At London - Parliament it took one building's
27 lists out of 30 for two frames, six times in four minutes, while the 3
others at the same place stayed: the building gone and what stands at its
foot left, which reads as wrecked. With the occlusion test skipped, that
building had no gap in the same drive, and whole-object drops there went
from 281 log lines to 85 (one drive each; the AI makes no two drives
alike). With the hold at 4 as well (below), two more drives there had 29
and 21, none of them an object losing most of its lists; what's left is
single-list objects at the edge of the view.

**Changed** (Steady Distant Scenery on, the default; off is the game's own
behaviour; in netplay the host's setting, as before):
- func_800ABF38 answers "not hidden" at once (a hook at its entry;
  `src/game/steady_scenery.cpp`). It only reads memory, and
  func_800AC538 is its only caller outside itself. Everything in view and
  range is drawn; depth testing hides what's behind.
- The hold is 4 frames instead of 2, for the clip, which can flap at the
  edge of the view.

Drawing everything in range stays inside the game's per-frame limits:
Map Edge at Parliament peaked at 2995 draw items (room for 0x2000 above
Original, round 161) and 166 display lists (func_8007B1F0 takes 300),
with no draw refused; Original peaked at 910 items (the game's 2288).

**Ruled out here:** the draw queue refusing draws (none, at any distance);
detail levels flipping back and forth (kind 0 and kind 1 pick a level by
distance with no hysteresis, but no A-B-A flip showed in a Parliament
drive). Left in the log and taken as the game's own: a light at
Parliament that blinks off for 2 frames in 11, and small slots on burning
or damaged buildings cycling through shared lists (0x8040xxxx-0x8043xxxx).

**Flicker log** (`BTGA_FLICKER_LOG`, round 238): it now leaves out lists
built anew every frame (the Mtx pools, the lights, the moved display
lists), keeps 8 frames and skips places whose lists changed in 5 or more
of the last 7 steps (animations), and numbers views by camera: the same
eye reuses its number and draws under a 2D projection (the HUD) aren't
kept. Before this the log was flooded by lights lists and spinning HUD
icons, and every projection reload made a new view.

**Note for testing here:** `pkill` doesn't stop the game under Xvfb; an
earlier batch ran with a dozen copies at once, and its numbers (which
favoured the change far more) were thrown out.

## 2026-12-22, round 238: a flicker log for the owner to run (issue 7)

**Owner (Windows):** the sky on the ground is fixed (round 237). The building
flicker still shows sometimes: a building in its destroyed state for a frame
or two.

Nothing more to find without running the game (no ROM here), and the owner
can catch it now, so this round adds a log to run where it happens:
`BTGA_FLICKER_LOG=<file>` (`src/game/flicker_log.cpp`, called from the sky's
renderer wrapper with the game's own frame before the sky changes it; only
reads). Each frame it lists the game's draws (each display-list call at the
level of the last modelview load, as the queue walker emits a record),
keyed by view, list and the matrix's translation, and writes a line for
every one missing for one or two frames between frames that have it: time,
frame, view, list, Mtx, place, distance from that view's camera (solved
from its projection, `btga::view_camera` in sky.cpp), how many of the other
lists at that place were still drawn, and any drawn there only in the gap.
So a line tells apart:
- one piece of an object gone while the rest is drawn (round 223's
  second pieces of two-piece objects): "kept 1 of 1";
- a whole object culled: "kept 0 of N", nothing new;
- a different model in its place for those frames (the damaged model, or
  another detail level): "only in the gap: <list>".
Pausing the game writes a "paused" line, a mark for "just saw it". Moving
things change place every frame, so they never show as gaps.

**Checked here:** builds; a standalone test of frames with a two-piece
object losing its second piece for one frame and another object's model
swapped for two: both reported as above, with the right distance.

## 2026-12-22, round 237: Custom sky picture showing on the ground

**Owner (Windows, round 236's build):** the flickering seems better; only one
spot where a building briefly showed its destroyed layer. But sometimes the
custom sky picture is drawn on the ground (a screenshot: the ground tiles of a
plaza on a Europe map show the sky picture, tiled).

**Cause** (`src/game/sky.cpp`): the textured dome loads its 32 x 32 picture
into the first 2 KB of TMEM, and afterwards only the tile settings, the
texture image and G_TEXTURE were put back, on the assumption that the game
loads its textures again before drawing. It doesn't always: here a ground
texture loaded before the view's projection was drawn after it with no new
load, so it read the dome's picture from TMEM, and RT64, hashing that TMEM,
swapped in the custom image. (Simple has no texture, so it wasn't affected.)

**Fix:** `texture_state()` now also puts TMEM back. From the projection
backwards it finds the game's last loads (LoadBlock, LoadTile, LoadTLUT)
until every word of the dome's 2 KB is accounted for (at most 32), and the
dome's list does them again in their order, each with the texture image (its
segment resolved as it was then) and load tile it had; then every tile those
loads or the dome touched gets its last descriptor and size before the
projection (a LoadTile's size as a SetTileSize), then the image and
G_TEXTURE. The list has room (about 790 of 1016 commands at most).

**Checked here:** a made-up frame (a 32 x 32 texture through a segment that
then moves, one in TMEM's upper half, a 4-row LoadTile on tile 6, then the
projection and a draw): a TMEM simulator over the game's commands gives the
same contents for all 512 words, and the same tiles, with the sky inserted
as without it.

## 2026-12-21, round 236: depth precision at the farther draw distances (issue 7)

**Request:** fix the building flicker (GitHub issue 7) from what's already
known; no new testing for now. No ROM in this container, so nothing here ran
in the game.

**What the data points to.** The issue's reporter sees it only with an
extended Draw Distance, and "at a distance" (the Slave Fortress building
disappearing and reappearing, with Steady Distant Scenery on). The owner's
clips (rounds 223-224): a building's dark side face showing for a few frames,
only while moving, not changed by Steady Distant Scenery, frame rate or
anti-aliasing. Rounds 217-221 found and held the game's own one-frame culls;
what's left behaves like depth precision: fine standing still, changing
with every camera move, the same at any frame rate.

**Why.** The game's projections have near 16 (the cutscene camera's is
logged in round 108; the gameplay one is presumably the same). RT64 holds
clip z and w as 32-bit floats and its depth buffer is D32_FLOAT, so in
both the depth difference between two surfaces d apart at distance D is
about 16 * d / D^2 against a float step of 6e-8 near 1. The smallest
separation it can tell apart (depth buffer alone):

| Distance | near 16 | Far's 23 | Very Far's 32 | Map Edge's 48 |
|---|---|---|---|---|
| 5,000 | 0.09 | 0.07 | 0.05 | 0.03 |
| 10,000 | 0.37 | 0.26 | 0.18 | 0.12 |
| 20,000 | 1.5 | | 0.74 | 0.50 |
| 30,000 | 3.4 | | | 1.1 |
| 40,000 | 6.0 | | | 2.0 |

A simulation of the vertex maths (world positions up to 20,000 away, the
combined view-projection in float32, as RT64's RSPProcessCS does) put
surfaces 2 units apart in the wrong order 3% of the time at 20,000 with
near 16 (0.1% with 32), 37-42% at 30,000 (1-7% with 39-48), 63% at 40,000
(16% with 48). On the N64 nothing was drawn past 5,000. A different
computation order in RT64 only helps by a constant: the depth is in the
small difference between clip z and w, which float32 rounds whatever order
they're computed in. The near plane is the one lever that scales.

**Change** (`src/game/view_distance.cpp`, hook at `guPerspectiveF`'s entry,
0x80109090): with Draw Distance above Original, a projection whose far plane
is the draw distance (`0x8023A060`; gameplay and the camera scripts) and past
5,000 gets near x sqrt(far / 5000), at most x3: 23 at Far, 32 at Very Far, 48
at Map Edge for a one-player level. The fog word (`btga_fog_word`) is
re-fitted to the same distances: 1 - z/w scales by the same k at every
distance, so the multiplier becomes m / k and the offset o + m(1 - 1/k)
(checked numerically: within 0.01/255 of the original fog at every
distance). Original Draw Distance is unchanged, and so are the intro and
credits (far 32767, draw distance 0). In netplay the draw distance is the
host's, so every PC builds the same matrix (it's in game memory).

`BTGA_NEAR_PLANE=<n>` (testing, not in netplay) sets the near plane of those
projections at any Draw Distance, for A/B: 16 is the game's own, 64 a
stronger setting. The console prints `[Depth] near ... far ... fog scale
...` whenever it changes.

**Costs:** geometry nearer the camera than the new near plane is cut (16
on the N64). The gameplay camera is behind the tank; things it passes very
close to (a wall when backing into it) cut a little sooner. Not a concern
at Original. Draws with a fixed primitive depth (none known in gameplay)
would sort slightly differently against the scene.

**Checked here:** builds; a standalone test of the hooks (Original 16 /
64009D00 unchanged; Far 22.85 / 45F8BB08; Very Far 32.32 / 3178CF88; Map
Edge 48 / 214FDFB1; the intro's projection left alone; the override).
The sky's eye and far plane (`find_eye`) are solved from the matrix, so
they follow.

**Owner's test** (round 237): better; one spot where a building briefly
showed its destroyed layer.

**Next owner's test:** Very Far or Map Edge, driving where buildings flickered
(Parliament, Slave Fortress); and look for anything cut close to the camera.
If it's better but not gone, try `BTGA_NEAR_PLANE=64`; if Original Draw
Distance still flickers, it's something else (this changes nothing there).

## 2026-12-21, round 235: Sky: Custom Image (the player's own picture)

**Owner, the next day: the sky works** (tested on Windows).

The third Sky choice, after round 234's Simple. **Choose Sky Image** (a
button under the Sky option) takes a picture; **Custom Image** puts it on
the dome. PC only, off in netplay like the rest of Sky.

How the picture gets drawn: the dome is drawn textured with a stand-in, and
RT64's texture replacement swaps the player's picture in, full size and
filtered as RT64 does texture packs.

- The stand-in (`src/game/sky.cpp`) is a 32 x 32 RGBA16 texture at
  0x80D03000 with every byte 0x3C. All its bytes alike, TMEM holds the same
  however the load orders them, so RT64's hash of it can be computed ahead
  of time with RT64's own `TMEMHasher::hash` (version 5): `2fe75dc791e70daf`.
  It's loaded with a load block (G_TX_WRAP and mask 5 round the sky, so the
  sample width is the mask's 32; clamped top to bottom, 32 from the tile
  size). If the picture didn't load, the stand-in shows as it is: a sky
  blue (58,132,247).
- The dome now has 32 segments and 17 rings (-90 to 90 degrees), and each
  ring has one more vertex than segments: the last sits where the first is,
  at texture s 32, so the picture's edges meet. A band is drawn 15
  segments at a time (two vertex loads of 16). Texture coordinates make it
  an equirectangular panorama: s once round, t from straight up (0) to
  straight down (32). Simple uses the same dome.
- After a textured dome, the texture state the game had before it is put
  back (its last G_SETTIMG, the load and render tiles, the render tile's
  size and G_TEXTURE before that point; G_TEXTURE off if the frame has
  none). TMEM itself the game's next load fills again.
- `src/main/sky_config.cpp` (the option, the button, PC only): the picture
  is read with stb_image (PNG, JPEG, BMP, TGA...), 64 x 32 to 8192 x 4096
  (RT64 keeps it uncompressed, 128 MB at the most). A 2:1 PNG is copied as
  it is; anything else is written as a PNG. One 3:1 or wider is taken as
  the sky alone: it becomes the top half of a 2:1 picture (rows resampled to
  fit), and the bottom half repeats its bottom row. The result is the app
  folder's `sky/sky.png` (written beside it, then renamed over it), with a
  `sky/rt64.json` mapping the stand-in's hash to it (preload, no half-texel
  shift; rewritten whenever Custom Image is applied, so a newer RT64 hash
  version can't leave it stale).
- `lib-patches/RecompFrontend/0024-game-texture-directory.patch`:
  `recompui::renderer::set_game_texture_directory(path)`, a folder loaded
  after the mods' texture packs. The sky folder is handed over only while
  Sky is Custom Image with a picture there (so the picture isn't in video
  memory otherwise); with none, Custom Image draws Simple.

Checked here, with standalone tests:
- the dome's display list (vertex loads within the 32-vertex buffer,
  triangle indices up to 31, 643 commands, the texture commands);
- RT64's replacement database parser reads the generated rt64.json back as
  preload, no shift, the same hash;
- the conversion: a 2:1 PNG copied as is, a 4:1 JPEG made a 2:1 PNG, and
  too big, too small, not a picture and missing files refused with a
  message.

Not run in the game (no ROM here). Things to look at first if it's wrong:
the stand-in's blue instead of the picture (the hash or the folder not
loaded: RT64's log says whether it loaded the folder), or the picture
mirrored left to right (the dome assumes the game's world is right-handed,
Y up).

## 2026-12-21, round 234: Sky (Graphics tab): Original or Simple

Issue #9 asked for skyboxes. The game has none: it clears the screen to the
level's sky colour (func_8007A250's G_SETFILLCOLOR / G_FILLRECT) and draws
the 3D over it. The plan is a Graphics-tab **Sky** setting: **Original**
(the default, the game's flat colour), **Simple** (a gradient made in code,
this round) and later **Custom Image** (the player's own picture, through
RT64's texture replacement). PC only (the option isn't registered on
Android) and off in netplay whatever it's set to, so every player sees the
game's own sky.

**Simple** (`src/game/sky.cpp`) is a renderer wrapper like own_view's,
outside the netplay one (main.cpp: `wrap_sky_renderer(rdram,
netplay::wrap_renderer(...))`). Before RT64 reads a frame, while the play
state (0x802195C8) is 3, 5 or 7:

- The frame's commands are walked. The horizon colour is the frame's first
  G_SETFOGCOLOR, else the frame clear's fill colour (RGBA5551).
- Each view's first perspective projection load (G_MTX, projection, load;
  w column not zero) is replaced by a call to a list of ours at 0x80D00000
  (free: the display lists end at 0x80CC0000, the runtime's dummy
  framebuffer starts at 0x80E00000). A frame that calls viewport lists only
  gets a sky under one of them, and a command the renderer meets more than
  once is left alone (a second dome would cover what was drawn before it).
- Our list: the same projection load, then pushes RT64's geometry mode,
  other mode and combiner; shade only, no depth test or write, no fog or
  culling; a modelview of the camera position and a scale; a dome of 9
  rings by 16 segments (two rings to a vertex load, 32 vertices), then pops
  it all. Everything the game draws afterwards covers it.
- The camera position comes from the view-and-projection matrix (where clip
  x, y and w are 0), and the far plane's distance along the view from where
  z/w reaches 1; the dome's radius is half of that.
- Colours: the horizon colour at and below the horizon, rising to
  (r 0.82, g 0.87, b 0.95 + 5% towards white) overhead along sin^0.7 of the
  elevation. For 128,144,160 that's 105,125,157 at the top: barely
  noticeable, as asked.
- The replaced command is put back once RT64 has read the list.

Checked here with a standalone test (the camera and far plane of a known
guPerspective / look-at matrix come back to within a unit and 0.3%; the
dome's visible vertices are at NDC z 0.993, inside the depth range; an
orthographic projection is refused; the command is restored). Not run in
the game: there's no ROM here. `BTGA_SKY_LOG=1` logs the first 30 frames'
findings (views, colour, camera, far plane).

## 2026-12-21, round 233 (Android branch): netplay on Android, with PCs

The Android side of round 233 (main's entry below has the shared part: the
build ID, the stick, the chat). Main's work merged in first (rounds
231-233); `src/` and `include/` are now the same on both branches apart
from `src/android/`, and both give the same netplay build ID (`git
ls-tree` over the files `cmake/NetplayBuildId.cmake` lists, hashed;
checked equal on both branches' heads).

- `BTGA_NETPLAY` is on for Android too (the runtime's patches, deterministic
  mode included, now apply there).
- The launcher (`src/android/android_launcher.cpp`) has Netplay under Start
  Game, and its update callback runs netplay's (the update check's line, a
  `BTGA_NETPLAY` session).
- `BattleTanxActivity.httpGet` for `src/netplay/http_get.cpp`; the
  INTERNET permission in the manifest.
- CHAT: drawn and handled by `TouchControlsView` (in its own surface, like
  the controls: a view over SDL's surface left a black strip before), left
  of MENU at the top, or under MENU if it would run into L. Shown while the
  chat can open (`nativeChatButton`: the Touch Controls tab's Chat Button
  and `btga::netplay::chat_button_state`), with a gamepad in use too. A tap
  opens the chat with the keyboard; while the chat is open it brings the
  keyboard back if it was put away. Its finger is kept from descore's moves
  (a drag would slide onto START).
- The keyboard doesn't resize the game (`adjustNothing`); the window takes
  no space for the system bars or the keyboard, and the bars are hidden
  again once the keyboard closes (trwrecomp 30e99c9). No green focus box
  after controller input (trwrecomp 0f7da86). On focus loss the touch
  controls and every held key and gamepad button are let go (trwrecomp
  59f8e46): a held button would otherwise stay down, for every player.
- RecompFrontend 0023 (trwrecomp's 0029): the Netplay screen's text boxes
  turn SDL's text input on while focused, so the keyboard shows.
- `android/README.md`: a Netplay section.

Compile-checked with NDK 28.2 for arm64 (src/netplay, the touch controls,
the launcher, main.cpp, the patched ultramodern and the text box; the Java
with javac against API 35). No APK here: no ROM in this container for the
recompiled sources. Not tried on a phone yet.

## 2026-12-21, round 233: netplay on Android, with PCs

Owner: cross-platform netplay between Android and PC works in the Rage Wars
port (PaxDino, trwrecomp 0fe25d2 and its follow-ups); do the same here.

What a phone and a PC must agree on, checked for this port:
- The build check. The ID was the last commit touching the game's files,
  and the Android branch has its own commits, so a phone never matched a
  PC. Now `cmake/NetplayBuildId.cmake`: a hash of what the committed files
  hold (`git ls-tree`), over the TOML configs, symbols, `patches/`, `src/`
  and `include/` (not `src/android/`), `lib/N64ModernRuntime`'s commit and
  `lib-patches/N64ModernRuntime/`. Not the renderer, the menus' library,
  their patches or the build files, which don't change what the game
  computes. So the Android-only parts of `src/main/`, `src/game/` and
  `include/` (all behind `__ANDROID__`) are now on this branch too, and the
  two branches keep those files the same.
- The stick. Each device converts every player's stick from the floats
  sent (`controller_read`), and ultramodern's `convert_to_n64_range` used
  atan2f, sinf and cosf, whose last bit differs between C libraries.
  N64ModernRuntime 0005 (trwrecomp's): the same from x / r, y / r and the
  folded angle's sine and cosine; identical to the old one at all 641601
  points of an 801 x 801 grid on x86.
- The recompiled code's float-to-int conversions (out of range, NaN) are
  x86's on arm64 already (N64Recomp 0001, round 186), and Android builds
  don't fuse FMAs (`-ffp-contract=off`). This port's own hooks have no
  trig; `std::round`/`lround` are exact.
- The intro's nuke flash fix (Android only, `btga_frame_clear`) writes two
  commands into the game's display list, so the game's memory would differ
  from a PC's: left out in the deterministic mode.

Netplay code for Android (behind `__ANDROID__`, shared with the Android
branch): `http_get.cpp` asks `BattleTanxActivity.httpGet` (Java's
HttpURLConnection; http and https only, no redirects, 64 KB at most).
The chat: Android's keyboard shows while SDL's text input is on, so it goes
off again when the chat closes; the box moves up above the keyboard while
typing (58% from the bottom, 6 lines); `chat_button_state` and
`chat_open_by_button` for the CHAT button; Chat's controller default is the
left stick click on Android (free in this port's defaults), and saved
profiles with no Chat binding get the defaults once
(`chat_defaults_android_v1` beside the config). Leave Game closes the app
on Android (it can't start itself again); the Netplay screen's chat line
and the "far out of step" message name CHAT and MENU there. The Touch
Controls tab has Chat Button (on by default).

The Android side (CHAT drawn by the touch controls, the keyboard, HTTPS,
the launcher's Netplay) is on the Android branch: see its round 233.

`net_log` with no arguments passed its text as the format, which the NDK
build stops on (`-Werror=format-security`): those go out with fputs.

Compile-checked on Linux; the Android build in the Android branch's entry.
Not tried yet: a phone and a PC in one game. If they part, the netplay log
says "the games differ at controller read sweep".

## 2026-12-11, round 232: DS4Windows no longer closes the game on launch

From PaxDino (the Rage Wars port's issue 7, fixed there in trwrecomp
27bdae5): on Windows, with DS4Windows running and HidHide not hiding the
real controller, the game closed on launch. SDL saw the PS4/PS5 controller
twice plus DS4Windows' virtual Xbox 360 controller, and SDL's HIDAPI
PlayStation driver opening a controller DS4Windows already holds crashed.
The reporter confirmed SDL_JOYSTICK_HIDAPI_PS4=0 and SDL_JOYSTICK_HIDAPI_PS5=0
fixed it. This port starts SDL the same way (same hints, SDL_Init in
create_gfx), so it had the same problem.

Fix, ported as is (`avoid_ds4windows_conflict` in `src/main/main.cpp`):
on Windows, just before SDL starts, a process snapshot
(CreateToolhelp32Snapshot) looks for DS4Windows.exe; if it's running, the
PS4 and PS5 HIDAPI hints are set to 0 and that's logged. SDL then sees
PlayStation controllers through Windows' generic path, and the DS4Windows
Xbox controller is the one to play with anyway. Players without DS4Windows
keep the PlayStation driver (rumble, light bar). The environment variables
still override the hints.

Not needed here: trwrecomp 798ea5a (stdout and stderr reopened onto one
log file overwriting each other). This port only reopens them onto the
console window (`--help`, `--list-settings`), never onto a file.

Compile-checked on Linux (the Windows part is the same code as
trwrecomp's); not tested with DS4Windows.

## 2026-12-10, round 231: About

Owner: a simple About page with the credits, and "by wootbeer" with a link
to their GitHub.

The launcher's menu has About above Exit (`show_about` in
`src/main/main.cpp`): a prompt with the name and version, "by wootbeer", a
line that it's an unofficial port, the main projects it's built with
(N64Recomp and N64ModernRuntime, RT64, RecompFrontend, lsfg-vk and DXVK's
shader compiler for Lossless Scaling frame generation, and the libraries
and fonts whose notices ship) and a pointer to the release's `licenses`
folder, which has every notice (`tools/package-windows.ps1`,
`package-linux.sh`). Its "wootbeer on GitHub" button opens
github.com/wootbeer (SDL_OpenURL, as Add to Steam opens Steam); Close
closes it. Six entries still leave the menu clear of the title (round 143's
concern): it grows upward by one entry's height.

Compile-checked only: this cloud container has no ROM, so no game build to
run it in.

## 2026-11-22, round 230 (Android branch): 0.1.13 on Android

Main (0.1.13, rounds 189-229) merged into the Android branch. Conflicts:
`src/main/main.cpp` (Android's startup, touch input and launcher kept beside
the command line, netplay's input hook and Restart), `crash_handler.cpp` (the
aarch64 registers beside the x86-64 ones), `README.md`. The lib patch sets
(RecompFrontend 19, rt64 22, plume 8, N64ModernRuntime 4, N64Recomp 1) apply
in order on clean submodules.

Android differences:
- Netplay is off (`BTGA_NETPLAY` defaults OFF for Android): its web requests
  (matchmaking, the update check) go through the curl program, which Android
  doesn't have. So no Netplay entry or Chat control.
- No Restart (as snprecomp): the system starts the app, so `btga::restart`
  sets no callback and the menu shows no Restart button or choice.
- No portable default and no Add to Steam (the app keeps everything in its own
  storage; its launcher is `src/android/android_launcher.cpp`'s, with Change ROM).
- The crash log's host call stack (round 206) uses `_Unwind_Backtrace`:
  bionic's `backtrace()` needs Android 13.
- versionCode 5, versionName 0.1.13.

## 2026-11-22, round 229: 0.1.13

Version 0.1.13 (`version_string` in `src/main/main.cpp`), approved by the
owner after Restart was confirmed on Windows. Tagged `v0.1.13` for the
update check (round 222). Netplay players need the same version, so 0.1.12
and 0.1.13 can't play together; the Netplay screen points 0.1.12 players to
the new release. The Android branch gets it with the Android update.

**Release scan:** no probes or debug prints left (round 228's temporary
relaunch delay was removed before its commit); the new `BTGA_RESTARTED`
variable is set only by Restart, for the new start, and cleared there; no
ROM, ROM-derived or Lossless Scaling files tracked. New lib patch since
0.1.12: RecompFrontend 0022 (Restart).

**New since 0.1.12:**
- Restart in the menu's header and in the quit prompt (round 228).
- Portable by default for new installs; existing installs keep their profile
  folder (round 226).
- Command-line options: every setting by its id, `--rom`, `--play`,
  `--fullscreen`/`--windowed`, `--list-settings` (round 226,
  COMMAND_LINE.md).
- Turrets keep the game's own range with a longer Draw Distance (round 227).
- README: features list, Gun Buddy Mod link.

## 2026-11-22, round 228: Restart in the menu

Owner: a Restart button like snprecomp's.

Ported from snprecomp's round 12. `lib-patches/RecompFrontend/0022` (its 0023,
rebased onto ours) gives the menu's header a Restart button between Quit and
Close, and the quit prompt (Quit, Alt+F4, closing the window) a Restart choice
between Quit and Cancel. Once the game has started, the button asks first ("Are
you sure you want to restart?"); in the launcher it restarts straight away. Both
show only when the game has set a restart callback.

`src/main/restart.cpp`: the callback marks the restart and quits as Quit does,
so in netplay the other players are told (btga::netplay::quitting, as before).
Just before the process ends (main's end, or the quiet shutdown-fault exit in
`crash_handler.cpp`), the game is started again with the same command line:
`CreateProcessW` with `GetCommandLineW()` and `AllowSetForegroundWindow` on
Windows; on Linux `posix_spawn` of the AppImage (`$APPIMAGE`, since the
executable's mount goes away with the process) or `/proc/self/exe`, with the
same arguments and environment. The new start gets `BTGA_RESTARTED=1`, and the
command line's settings are skipped (`src/main/command_line.cpp`): they were saved
at the first start, and a change made in the menu since would otherwise be
undone. `--rom` and `--play` still count.

Tested (Linux, Xvfb): in the launcher, the header's Restart starts the game
again at once, with the same arguments; started with `--mouse_stick=Turn` and
changed to Off in the menu, it's still Off after the restart. In-game, the button
asks first, and the quit prompt shows Quit / Restart / Cancel; Restart from there
quits the game and starts it again, with no crash log.

**Owner (Windows): Restart from the launcher worked; from in-game it just closed
the game.** Cause: quitting a game frees its memory while the game's threads
still run, and their faults end the process quietly (`crash_handler.cpp`'s
shutdown faults), which also calls relaunch_if_requested. When main had already
begun starting the new process, that second call returned at once and the
process ended under it; Windows' CreateProcess takes long enough to lose that
race every time (no game threads in the launcher, so it worked there).
Reproduced on Linux with a temporary 1 s delay before the spawn: the game closed
and nothing started. Fix: a second caller waits (up to 10 s) until the first
has started the new process. Also as snprecomp: a quit that gets stuck after
Restart starts the game again and ends after 5 s. With the delay, and without,
in-game Restart now starts the game again.

**Confirmed (owner, Windows):** Restart from in-game works.

## 2026-11-22, round 227: turret range no longer grows with Draw Distance

Report (via the owner): with a long or maximum draw distance, turrets open fire
from much farther away, in both BattleTanx ports; more noticeable here, where
they used to have a shorter range than in the first game.

**Cause:** the gun emplacements' range checks (func_800E3460 at 0x800E36A8 and
0x800E3874; a third copy at 0x800E3404 is never called) use the draw distance
at 0x8023A060: (draw distance)^2 * 0.92 (0x80075C74-0x80075C80, read from game
memory), a third of that for one kind. That's about 96% of the draw distance:
3400 at a one-player level's start, growing to 5000 as the frame-rate governor
(func_80099FE8) raises it. Draw Distance multiplies the draw distance (Far x3,
Very Far x6, Map Edge 45000), so the turrets' range went with it. The value's
other readers are rendering only: the scenery drawer, the camera projection
(func_800A72C0, func_800A7664), the object view test (func_800AA664, reached
only from the draw functions through func_800AD14C), the camera scripts.

**Fix** (`src/game/view_distance.cpp`): the draw distance the game would have
without the option is kept beside the real one: set at the same stores (scene
start, camera scripts) before the option scales them, and stepped by the
governor's own rule at its once-a-second check (hook at L_8009A1B4, $a0 the
frames of the last second: under 20, -50 down to 1801; otherwise +50 under
5000). The turrets' range checks get it (hooks right after both loads) when
Draw Distance is above Original.

Tested (temporary prints): at Original, the kept value follows the real one
through a mission 1 drive (3400 to 5000); on Houses of Parliament at Far, the
turrets' range checks read 10200 before and now the game's 4250-5000, as
without the option. In netplay it's from the game's state and the host's
Draw Distance alike on every PC.

**Confirmed (owner, Windows):** fixed.

## 2026-11-19, round 226: portable by default; command-line options

Owner: portable by default (existing players left as they are), and command
line arguments for nearly every setting, to start straight into the game and
to select the ROM.

**Portable by default** (`btga::cli::default_to_portable`, in
`src/main/command_line.cpp`, called after the program id is set and before
anything reads the app folder): when there's no `portable.txt` in the working
folder (the game's: assets load from there too), the folder holds `assets`,
and the profile folder (`%LOCALAPPDATA%\btgarecomp`, `~/.config/btgarecomp`)
doesn't exist yet, `portable.txt` is created there with a note on what it
does. Not under an AppImage or Flatpak or with `APP_FOLDER_PATH` set; a
folder that can't be written (Program Files) stays on the profile, as before.

**Command line** (`include/btga_command_line.h`, `COMMAND_LINE.md`, in both
packages):
- Any option of the General, Graphics, Sound, Cheats and Hacks tabs by its id:
  `--<id>=<value>`, `--<tab>.<id>=<value>`, `--set <id>=<value>`. Choices by
  key or name (case and spaces ignored) or number, numbers within range (`%`
  allowed), switches on/off/true/false/yes/no/1/0. Applied after the saved
  settings load (a tab needing Apply gets it applied), and saved: the tabs
  without Apply save whenever they're closed, so a one-run setting would end
  up saved the first time its tab was opened anyway.
- `--rom <file>` (or a file name alone, as frontends pass it): as Load ROM.
- `--play` (`--start`, `--skip-launcher`): as Start Game, a few launcher
  frames in (the mod game id updated, the menus hidden).
- `--fullscreen`, `--windowed`, `--list-settings` (after the settings given
  with it), `--version`, `--help`; the runtime's `--game`/`--game-mode` and
  netplay's `--netplay` left to them.
- Problems (an unknown option or setting, a bad value, a ROM that can't be
  used, `--play` with no ROM) go to stderr and a "Command line" prompt on the
  launcher; the game starts anyway.
- On Windows the arguments are read as UTF-8 from the wide command line (ROM
  paths with any letters), and the GUI build prints help and lists to the
  console that started it (AttachConsole).

Tested here (Linux): --help, --version, --list-settings (every tab's options,
values and current value); settings applied and saved to the tabs' JSON, and
an unknown setting, a bad value and a missing tab's id shown in the prompt;
`--play "<ROM>"` with an empty settings folder loads and stores the ROM and
goes straight into the game's intro; portable: a fresh game folder with no
profile folder got portable.txt and its settings beside it, one with a
profile folder was left on the profile. The Windows-only parts (console,
wide arguments) are built only there; to be checked on Windows.

README: the portable line updated, a Command Line section pointing to
COMMAND_LINE.md.

## 2026-11-15, round 225: 0.1.12 (netplay)

Version 0.1.12 (`version_string` in `src/main/main.cpp`), approved by the
owner after a netplay test between their two Windows PCs on the release
build (join codes, a match, tunnels). PC and Linux; the Android branch gets
it with the Android update. The update check (round 222) compares this with
GitHub's latest release tag, so the release is tagged `v0.1.12`.

**Release scan:** no probes or debug prints left (rounds 217-225's are kept
outside the repo); the BTGA_* environment switches are netplay's testing
aids, inert unless set; no ROM, ROM-derived or Lossless Scaling files
tracked. New lib patches since 0.1.11: N64ModernRuntime 0001-0004
(deterministic mode, mods off unsaved, aspect ratio override, dummy
framebuffer), RecompFrontend 0017-0021 (screen held, F1/F10/F2 menu keys,
Chat input). A two-player Tank Wars match on this build in the sandbox:
3764 frames the same on both.

**New since 0.1.11:**
- Netplay (rounds 197-202, 208-216, 222): online play for up to 4 players in
  lockstep, from the launcher's Netplay screen (join codes, public games,
  UPnP), each PC its own player's full-screen view and HUD, chat (T),
  the host driving the menus, a stand-in when the host leaves, Leave Game,
  a version check against other players and against GitHub's latest
  release. Mods, sound packs and the BattleTanx 1 sounds are off online.
- Steady Distant Scenery (Graphics, on by default; rounds 217-219): distant
  buildings and fences no longer blink out for a frame.
- Tank shadows no longer flicker with frame interpolation (round 220).
- Windows: debug runtime check and DPI awareness for TVs and Windows 11,
  the window brought to the front, the launcher's spacing on a TV, Add to
  Steam, crash logs for crashes outside game code (rounds 203-207).
- README: links to the Gang Mod and the mod template.

**Known, not fixed:** a small snap of the view as a netplay match starts
(round 216's fix not confirmed; the owner didn't notice it in the last
test); buildings sometimes flickering between intact and damaged while
moving (round 224, intermittent, not reproduced).

## 2026-11-14, round 224: buildings flickering between intact and damaged (not found yet)

Owner: the flicker is a building switching between its intact look and its look
after being shot once, on lots of buildings in lots of levels; Steady
Distant Scenery, frame rate and anti-aliasing make no difference. The owner's
second clip shows it on the Houses of Parliament: a building's dark side face
appears for a few frames and goes.

Checked (temporary probes, kept outside the repo as r224_probes.patch):
- The objects' model (+0x48) and kind (+0x4C) don't flip: in three minutes of
  mission 1 only 4 objects changed, once each (kind 2 to 0, the model's next
  record), most likely things that got hit.
- A model's pieces are separate faces side by side (a building's walls),
  not an intact and a damaged layer drawn over each other.
- func_800AA058 builds each object's lights (point lights near it, e.g.
  fires and explosions) from the per-frame allocator func_8007B190 (0x2000
  units of 8 bytes, falling back to the default lights when full): at most
  1650 used in mission 1.
- Mission 1 parked at the start, 80 screenshots: only moving things change
  (the pickup, a vehicle, the sandbox's screen filter), no building.

Not reproduced in the sandbox yet. Next: a still view of a flickering
building (where, which level) to probe exactly that object.

Then (owner): it only happens while moving, isn't at any one spot, and a later
test didn't show it at all, with other settings too. Also checked: each
object's lights (func_800AA058) are the same from frame to frame (the lights
lists rotate through three buffers at 0x8017CEE0, 0x8018CEE0, 0x8019CEE0; the
probe is r225_light_probe.patch). Left until it can be caught again.

## 2026-11-14, round 223: Parliament building flicker (owner's clip), still looking

Owner's clip (Houses of Parliament, Steady Distant Scenery on): buildings still
flicker, some "between their whole state and part of their destroyed state".
Measured on that level in the sandbox (Level Select, London - Parliament,
Original Draw Distance, about 2-3 minutes of driving each, temporary probes):
- Not detail levels: no type 2 or 3 scenery was drawn (the multi-level path in
  func_800AF978 never ran).
- Not the game's draw limits: at most 127 of 300 queue keys and 997 of 2288
  items a frame.
- One-frame gaps (round 217's probe): 22 frames, 28 objects, more than mission
  1. Many are the second piece of two-piece (kind 3 and 4) objects, queued at
  0x800B020C right after the first piece (0x800B015C / 0x800B01D0), which the
  probe didn't see missing in the same frame. Unexplained so far: both calls
  run together after the same test, and func_8007B1F0 returned no failure.
- The clip itself, frame by frame (60 fps): the Parliament's far face turns
  into its near one as the tank closes in (frames 66-69); no clear one-frame
  blink found by image differencing.

Asked the owner for the time in the clip and which building. Probes kept
outside the repo (scratchpad r223_stash_*.patch).

## 2026-11-14, round 222: netplay's update check; compared with PaxDino again

Owner: does netplay have PaxDino's update check? It didn't: round 198 ported
the Rage Wars port's rounds 134-185 but left out the update check from its
round 174 (the version labels in Hello/Welcome and the Worker's "version"
answer were ported).

**Update check** (`src/netplay/update_check.cpp`, `update_check.h`, from
PaxDino's `src/main/update_check.cpp`): when the Netplay screen first opens,
one anonymous request (the HTTP helper's generic user agent) to
api.github.com for wootbeer/btgarecomp's latest release, at most once a
launch, off the UI's thread. Only the tag is read and compared with this
build's version number by number; if it's newer, a line at the top of the
screen: "A newer version is out (X; you have Y). Everyone in a game needs the
same version: get it at github.com/wootbeer/btgarecomp/releases". Nothing is
downloaded. Netplay only (off with `BTGA_NETPLAY`). Tested with a small
harness against GitHub: 0.1.10 sees 0.1.11 as newer; 0.1.11 and 0.2.0 see
nothing. The game builds; the latest release is v0.1.11, so this build shows
nothing.

**Compared with PaxDino after its round 185:** 186 (window in front), 187
(Leave Game from an AppImage), 188 (build ID from the code's last commit), 192
(the Start held to the Welcome's settings) are here; 191 (no game thread
spinning) was this port's own fix; 189-190 (stick look) are Rage Wars only.
Before it, the Rage Wars-only parts (Controller Paks, profiles, crosshairs,
Unlock Everything, Extra Modes) don't apply. One deliberate difference:
Chat's default key is T only (Enter is Start, the pause, in this game).

## 2026-11-14, round 221: remaining scenery gaps investigated (nothing changed)

Owner asked to try round 218's leftover: objects whose farthest detail level
is empty, vanishing as the camera's distance wobbles at the threshold. Findings
(temporary probes, mission 1, Very Far, Steady Distant Scenery on, about 3
minutes of driving per run):
- Mission 1's scenery is all type 1 (one detail level): the level code in
  func_800AF978 (0x800AFC8C, 0x800AFF6C, 0x800B00C0) never switches anything
  there. A hold on level changes (9edbcc8) was reverted untested on a map that
  uses types 2 and 3.
- The remaining one-frame gaps (4-22 per run; the count varies a lot from run
  to run) all come from func_800AC538 failing for exactly one frame more than
  the hold. A 4- or 8-frame hold left as many (failure runs come in all
  lengths, and a one-frame gap is only seen at the end of one).
- All of them are close objects (well inside the draw distance) failing the
  view clip (func_800AAEA0), not the occlusion test (func_800ABF38, which only
  func_800AC538 calls). Skipping the occlusion test changed nothing measurable
  (the 2-frame hold already covers its one-frame gaps); passing objects whose
  ground rectangle is within 64 of the camera didn't help either. Most are
  likely at the screen's edges as the tank turns, so not visible; the probe
  can't tell.

Nothing kept. Next only if the owner still sees blinking: a clip of it, to
find what the probe can't.

## 2026-11-14, round 220: tank shadows flickering (interpolation IDs)

Owner: the shadows under the tanks flicker. (The Android branch only fixed their
jitter, with the IDs PC already has; its PLAN still lists a rare flicker.)

**How a shadow is drawn.** Each tank's shadow is a flat black quad (prim alpha
0x9F) under the hull, 70 x 148 for the starting tank, drawn with no depth
compare or update (render mode C8104240) in a bucket of its own right after the
ground. Its queue record's model display list is `gDPSetPrimColor(.., alpha)`
and a branch to the quad.

**What went wrong.** A temporary per-frame probe of the display list (mission 1,
three minutes of driving) found every tank's shadow drawn every frame, but its
matrix comes two ways: either the hull's Mtx (so it had the hull's ID, tank + 1)
or one built for it in the 0x8021B478 scratch (tank + 11 + 8 * k, as the first
part built there). Tanks switched between the two about 40 times in the run
(the player's tank around the end of the intro, the others while driving). On
each switch RT64 paired the shadow with the wrong transform from the frame
before (the hull, the Rattler cannon, or nothing) and blended or snapped it on
the in-between frames: the flicker. Counted as a scratch part, the shadow also
shifted the Rattler cannon's k.

**Fix** (`src/game/interpolation_ids.cpp`): a record whose model list is a
shadow's gets an ID of its own, its tank + 0x201, either way:
- the queue hook (func_8007B1F0, where the model list is `$fp`) records the
  shadow's Mtx under that ID, without counting it among the tank's parts;
- the walker's matrix-load hook (record in `$s1`) uses it for a shadow record,
  falling back to the hull's ID's tank;
- a new hook at L_8007B7A4 (`btga_interp_record_start`) forces a matrix load
  when the walker goes between a shadow's record and another with the same Mtx
  (the shadow and the hull can share one Mtx but not one ID).

Verified here: the same drive afterwards had 9082 shadow draws, all tank +
0x201, no switches and no one-frame gaps; the hull's other draws keep tank + 1.
The sandbox renders too slowly for in-between frames, so the owner's test
decides whether the flicker is gone.

**Confirmed (owner, Windows):** the shadows are stable now.

## 2026-11-14, round 219: Steady Distant Scenery on by default

Owner tested round 218's option on Windows: it works, and as a bug fix it
should be the default. Now On (the Graphics tab's default, and the setting
before the config loads); Off keeps the original game's blinking. Saved
configs that already have the option keep their choice.

## 2026-11-14, round 218: Steady Distant Scenery (Graphics tab, off by default)

Owner: at Original Draw Distance and Original resolution it's less, but
still noticeable, and not on an emulator. Higher resolutions add shimmer
(edges finer than a pixel); the rest is round 217's one-frame gaps.

Where the gaps come from (temporary probes, mission 1, Very Far, about 3
minutes): func_800AF978's occlusion list (func_800ABE6C) is almost always
empty; most scenery is drawn by its second loop, which runs each object
with its per-view bit (+0x4D) through func_800AC538, a test of its
rectangle against the view. 38 objects failed that test for exactly one
frame between two passes; none were dropped by the +0x4D bit.

**Option** (src/game/steady_scenery.cpp, Graphics: Steady Distant Scenery,
Off = the game's own): an object this view listed (hook at 0x800AFAE0) or
that passed func_800AC538 (hook at 0x800AFDE4) in the last 2 frames is kept
when it drops out. Kept objects draw like any other. In netplay it's the
host's setting for everyone (SharedSettings.steady_scenery, shown in the
session's settings), since it changes what the drawing code writes to game
memory; the history comes from the game's own results, the same on every
PC. Tested: the probe's gaps fell from 15-20 to 6-10 in the same drive;
a two-player match with it on, 3426 frames the same.

Still left: type 1-3 objects choose a detail level by distance
(0x80072F68-0x80072F8C) and the farthest can be empty, so one whose
distance wobbles at that threshold can vanish for a frame (the remaining
6-10). Not on an emulator per the owner; why it differs is not known yet.

## 2026-11-14, round 217: distant buildings blinking out (found where, not fixed)

Owner: distant buildings and fences flicker (clips from mission 1 and
London); still with Vulkan and at Framerate Original, so neither D3D12 nor
interpolation. Round 193's depth clip change is already in.

Probe (temporary, kept as a patch outside the repo): every queued draw
(func_8007B1F0: display list, matrix translation) per frame; a "gap" is one
drawn at the same place two frames before and two after but not in the
middle frame. Mission 1, driving and turning, about 3 minutes each:
- Original Draw Distance: about 3 frames with scenery gaps; Very Far: 13-19.
- Nothing appears at the same place in the gap frame: not a detail-level
  swap (func_800AF978 picks LOD 0-2 by squared distance against
  0x80072F68 / F6C / F70).
- The same with the cull factor k left alone (no Expand widening, no
  round 192 turn margin): 19 against 20 objects.
- The groups of about 15 gaps at one place are tanks (func_80094744 ->
  func_80092C38 -> func_800AE184), probably the game's own blinking.
- The frame-time measure (func_80097660 / func_800976AC -> 0x801B45A8) is
  never read: no time budget.

Where: scenery is queued by func_8009B0F0 -> func_800B0268 (per view) ->
func_800AF978, which first runs every map object (0x50-byte records, flag
+0x4E bit 0x80, per-view bits at +0x4D) through func_800AB980. That takes
the camera position truncated to integers and the object's ground
rectangle (+0x40..+0x46), rejects it past the draw distance (squared), and
clips the edges facing the camera against the view (func_800AAEA0), handing
them to func_800AAC14: apparently an angular coverage (occlusion) test,
where nearer buildings hide farther ones. An object judged hidden for one
frame is the gap. Next: log func_800AB980's inputs and result for an object
that gaps, and compare with an emulator at Original Draw Distance.

## 2026-11-14, round 216: own view from the match's first frame; fades; a message by the radar

Owner (join codes work between the two PCs; the TV's picture and menus
right now):
- **A snap as the match starts:** its first frames showed the split screen.
  They don't call the full-screen viewport list yet ("own view: 2 views,
  but no full-screen viewport" in every test log), so own_view left them.
  The list is there all the same (segment 1 at 0x138: the viewport's
  G_MOVEMEM, then the whole screen's scissor): its viewport is read from
  it. No such line in the logs now.
- **The tunnel's fade still a black band in the middle:** it isn't drawn in
  the view's span but with the HUD, over most of the player's view; the
  HUD pass moved it like a widget (16 from the edge). Rectangles over at
  least 90% of a view's width and half its height are now this player's
  stretched from the view to the screen, another player's left out. (The
  round 214 change for fills inside the span stays.) Not seen here.
- The kill message's digit starts a pixel from the radar's edge and went
  with the radar (a "2" beside it): rectangles now join a widget only when
  they touch or overlap (the letters of a word, a box and its icon, the
  radar's strips); the 3 within a view is gone.
3196 frames the same.

**Confirmed (owner, two Windows PCs, 2026-11-15):** the tunnel fades are good.

## 2026-11-14, round 215: the HUD's snap as the game pauses

Owner's video: elements snapped as the pause menu opened. The frame the
game pauses in (state 5 from that frame's controller read) still draws the
HUD, then the pause menu; the HUD pass ran only at state 3 or 7, so for
that frame the HUD showed where split screen has it. Now, paused, a frame
with rect-align commands (only HUD scripts write them, widescreen) is
taken as that one: the rects under its commands are moved as in play, and
what comes after the last of them (the pause menu) stays as it is. Later
paused frames have no HUD and no commands; unpausing goes straight to 3
with the HUD. Tested: four pauses, two of them in a frame with the HUD
(about 54 rects moved, the menu left), the pause menu itself unchanged;
4330 frames the same.

## 2026-11-14, round 214: own view's HUD laid out as one player's; fades over the screen

Owner (two Windows PCs, one on a TV): the weapon and ammo icons outside
their boxes, the radar cut off (top-left on the joiner's TV) or touching the
bottom, the health bar beside the boxes instead of centred; and in tunnels
half the screen went black.

Found here once the test sessions had the window's shape
(BTGA_NETPLAY_WSCALE: BTGA_NETPLAY sessions start before the window, so the
host's widescreen scale was 1 and no HUD anchoring happened):
- **Anchoring.** In widescreen, widescreen.cpp anchors each HUD element to
  an edge by its script x; in split screen a box (left of 120: the left
  edge) and its icon (between: none) parted. own_view.cpp now gives each
  rect-align command the anchoring of where its widget ends up (left of 120
  the left edge, from 200 the right, else none); a command that also
  anchors other rects (a message over the screen) stays, and its widget
  follows it. In a session widescreen.cpp writes a command for each element,
  even the same as the last, so elements don't share one (the same on every
  PC: the session's player count).
- **The radar** is one for both players in two-player, drawn half by each
  player's HUD (its map in two strips, 88-128 and 128-153) across the line
  between the views: each PC showed half. Rects of other players that touch
  this player's (between views only touching, within a view up to 3 apart)
  are kept; such a shared widget goes to the bottom on every PC.
- **The health bar** (rects at least 40 wide and at most 10 high, and what's
  inside its frame: the fill is as wide as the health left) moves on its
  own, centred at the bottom, unanchored.
- Up and down, widgets keep at least 16 from the screen's edge (the game's
  TV-safe margin).
- **Fades:** fill rectangles drawn inside this player's view (a fade, the
  black between places in a tunnel) are stretched from the view to the
  whole screen, as the 3D is. Not seen here (no tunnel reached in the test
  match); from the owner's video, where the black covered the joiner's old
  half.

Tested over 127.0.0.1 at 16:9: both PCs show the radar whole at the bottom
left, the health bar centred, the ammo icon and count in their box, as one
player's HUD; 3789 frames the same.

## 2026-11-14, round 213: chat while paused

Owner: the other players can't control the pause menu, so they should be
able to chat there. The chat now opens while paused too: for the players
whose input the pause menu doesn't take as in a match (any Chat key), for
whoever drives it (the host, or a joiner standing in for one that's gone)
as on the menu screens (Enter selects there, so it doesn't open the chat).
Tested paused: the joiner's line and the host's (by T) sent, the host's
Enter that sent it didn't pick Continue; 3951 frames the same.

## 2026-11-14, round 212: Chat as a control; chat where; the host drives the menus

As in the Rage Wars port (its rounds 160, 166 and 176):
- **Chat is a control** (Controls tab, RecompFrontend 0021, its 0017:
  GameInput::OPEN_CHAT): T by default (Enter is Start here), any key or a
  controller button can be bound. On a controller the Chat button again
  sends and B is Escape; Steam's on-screen keyboard is asked for when Steam
  started the game. The keys and buttons it takes are kept from the game
  until let go, a controller's too (chat_held_buttons).
- **Where it opens:** in a match and on the game's menu screens (Enter
  doesn't open it there, it selects), not while paused; a line open when
  the game pauses closes, keeping what's typed. From the game's state each
  sweep (chat_set_where: 3 or 7 a match, 5 paused).
- **The host drives the menus:** this game's shared menu screens (title,
  main menu, Game Setup, the map) already answer player 1's controller only,
  and Team Align and Gang Select each player's own (tested: player 2's keys
  changed nothing on Game Setup or the title). What was left: in a match
  the other players' Start is left out (only the host pauses), and while
  paused their whole read (the pause menu is the host's). After the
  stand-in for a host that's gone, so a joiner on their own still can.

Game states seen (0x802195C8): 0 title and boot, 3 the attract demo, then
1 and 2 for the front end (every menu screen 2), 7 the match's start, 3
playing, 5 paused. No clean screen id was found for Team Align and Gang
Select (not needed after the test above).

Tested over 127.0.0.1: player 2's Start in a match didn't pause; the host's
did; player 2's keys didn't move the pause menu; T while paused did nothing;
after Continue player 2's line sent. 4215 frames the same. Chat in the
Controls tab (keyboard: T).

## 2026-11-14, round 211: the joiner stands in for a host that's gone

From the Rage Wars port's round 183: a joiner whose host left or was lost
plays on alone, but the game's menus and its pause answer player 1's
controller only, so nobody could pause or quit. stand_in_for_host
(src/netplay/netplay.cpp, after the exchange): outside a match and while
paused, this player's read is player 1's too; in a match (state 3 or 7) only
its Start, so player 1's tank stands still. Tested: host killed mid-match,
"Lost the connection to the host" after the timeout, the joiner's Enter
paused it (Continue, Restart, Quit on their view).

## 2026-11-14, round 210: chat's Enter kept from the game; F1, F10 and F2

Owner: Enter that sent a chat line opened (or closed) the pause menu. The
chat's event filter drops the key's events, but the game reads the
keyboard's state, and Enter is also Start: the line closed on the key going
down, and the next reads saw Start held. As the Rage Wars port does
(chat_held_buttons): the keys the chat takes (T that opens it, Enter that
sends, Escape that closes, every key while it's open) are kept from this
PC's read, as the buttons bound to them in its keyboard profile, until let
go (src/netplay/chat.cpp, netplay.cpp). Tested over 127.0.0.1 in a match and
on the map screen: the line sent, no pause menu or selection, 3914 frames
the same.

The menu keys from the Rage Wars port (RecompFrontend 0018-0020, its
0003-0005): F1 and F10 open and close the menu like Escape, F2 opens it on
a chosen tab: Cheats normally, the Netplay tab (players, Leave Game) in a
session; F1 after F2 keeps that tab. Tested: F2 in a session opens Netplay.

## 2026-11-14, round 209: own view's HUD during the match

Owner (two Windows PCs): both players' HUDs showed on each PC, where split
screen has them. Reproduced here. The HUD pass ran only while the game's
state (0x802195C8) was 7, which round 201 took for "playing": it's 7 for the
match's start only (the intro and countdown, about 900 frames in two-player
Tank Wars), then 3 while it plays, 5 paused (func_800A8690). Round 201's
checks were all in those first seconds. Now 3 or 7. Tested over 127.0.0.1:
mid-match each PC shows only its own HUD at the screen's edges, paused the
menu as it is, 3850 frames the same.

## 2026-11-14, round 208: Netplay after Load ROM

Owner (Windows 11 PC, first run): after Load ROM, Netplay still said to
load the ROM first, until the program was started again. The runtime's list
of valid ROMs (recomp::is_rom_valid) is made once at startup
(check_all_stored_roms); select_rom stores a new one but doesn't add it, and
only the launcher's own Start Game remembers. open_screen
(src/netplay/online_menu.cpp) now checks the stored ROMs again when the game
isn't on the list. Tested: started with no stored ROM, put it back while the
launcher was up, Netplay opened its screen. The Rage Wars port has the same
check (its online_menu.cpp).

## 2026-11-14, round 207: the launcher on a TV

With Netplay and Add to Steam the launcher's menu (seven entries) reached up
into the title. As in the Rage Wars port (its rounds 142 and 143): Controls
and Mods are gone from the menu (they only opened Settings at their tabs,
which are still there), and the entries have 11 above and below (the
frontend's 16). Start Game, Netplay, Settings, Add to Steam, Exit; the title
at 25% from the top and the menu at 25% from the bottom (the frontend's),
well inside the edges a TV may crop. Checked at 1920 x 1080: clear of the
title.

## 2026-11-14, round 206: Add to Steam

The Rage Wars port's launcher option (its round 49), in the launcher before
Exit (src/main/steam_shortcut.cpp, include/btga_steam.h): adds this copy to
every Steam account on the computer as a non-Steam game, in
`userdata/<account>/config/shortcuts.vdf` (binary VDF, read and rewritten
keeping every other entry; the old file is kept as
`shortcuts.vdf.btga-backup`). App ID = CRC-32 of Exe + AppName with the top
bit set, as Steam makes it. Steam must be closed (it rewrites the file when
it exits): if it's running, the option offers to close it (`steam://exit`)
and waits on a thread. Run again, it updates its entry. Linux records the
binary with its folder as the start folder (assets load from there).

Artwork: the code that makes Steam's three pieces (portrait capsule, wide
capsule, hero) from a square cover and a wide picture is in, downloading
them from SteamGridDB only when the option runs, into the player's
`config/grid/`. The owner picked two plain SteamGridDB pictures (game
39008): a square cover (1024 x 1024) and a wide banner (920 x 430), the
full-size grid files of the thumbnails sent. Checked with the fake Steam
folder: the three pieces written (600 x 900, 920 x 430, 1920 x 620).

Tested with a fake Steam folder (HOME pointed at it) holding another game's
shortcut: that entry kept, ours added, a second run updated it with no
duplicate.

## 2026-11-14, round 205: crash logs for crashes outside game code

From the Rage Wars port's round 125: src/main/crash_handler.cpp now also
writes the faulting thread's name (the runtime and RT64 name theirs) and its
host call stack, each frame as module+offset: Windows unwinds from the fault
with the x64 unwind data (RtlLookupFunctionEntry / RtlVirtualUnwind, there
with or without symbols), Linux takes backtrace() from the faulting frame on.
Also the game thread's MIPS registers when a host register still points at
its recomp_context, and on Linux one report when several threads fault at
once. Not the port's crash_rdram.bin: N64 memory holds the game's code, and
players attach these files to public issues.

Windows Release builds now write line tables to BattleTanxGARecompiled.pdb
(/Z7 with -gline-tables-only; not RecompiledFuncs, -g0), with /OPT:REF kept
and /PDBALTPATH so only the file name goes into the exe;
tools/package-windows.ps1 keeps the .pdb in dist\ beside the zip, not in it
(it has the build machine's paths), for resolving a release's offsets.
Checked on Linux (SIGSEGV sent to the game): the log shows the thread and
eight frames. The Windows path is not built here.

## 2026-11-14, round 204: controller list; the window in front on Windows

More from the Rage Wars port, for the owner's Windows 11 TV PC:
- assets/gamecontrollerdb.txt (SDL_GameControllerDB, the port's copy; its
  notice in licenses/, packaged by both scripts), given to SDL before it
  starts (SDL_HINT_GAMECONTROLLERCONFIG_FILE, beside the exe first): only
  pads SDL knows are used, and pads like an 8BitDo Ultimate 2C in its
  DirectInput mode it doesn't know itself. The log now names each joystick
  and whether it's used. 751 mappings load here (Linux's section).
- The window in front (the port's round 186): Windows 11 could open it
  behind Explorer. create_window sets SDL_HINT_FORCE_RAISEWINDOW and raises
  it; ten launcher frames in, it's brought to the front again
  (BringWindowToTop and SetForegroundWindow with the foreground window's
  thread input attached), since the start can take a while. Leave Game's
  restart already allowed the new process the foreground
  (src/netplay/netplay.cpp). Only the SDL part runs here (Linux).

## 2026-11-14, round 203: Windows on a TV: debug runtime, DPI

The owner's second Windows PC (Windows 11, on a TV), with the netplay test
zip, the same two problems as the Rage Wars port's round 144:
- The exe wanted MSVCP140D_ATOMIC_WAIT.dll (Microsoft's debug runtime, only
  on PCs with Visual Studio). 0.1.11's exe names MSVCP140.dll, and nothing in
  the tree asks for the debug one: the build-release folder had been
  configured as another build type. tools/package-windows.ps1 now starts
  such a folder over, checks the type after configuring, pins
  CMAKE_MSVC_RUNTIME_LIBRARY to MultiThreadedDLL, and refuses an exe that
  names a debug runtime.
- The settings were bigger than the screen and cropped at the left and top:
  the process wasn't DPI-aware, so at a TV's display scale Windows stretched
  the window while RT64 sized its swap chain in real pixels. Now per-monitor
  DPI aware (SDL_HINT_WINDOWS_DPI_AWARENESS), and the first window is 16:9 at
  two thirds of the screen's height (at least 1280 x 720 where that fits),
  so not tiny on a 4K screen.

## 2026-11-13, round 202: netplay, "Waiting for player N..." during a stall

While the game waits for another player's input (`screen_held()` in
`src/netplay/session.cpp`), nothing new is drawn, so the message overlay never
reached the screen. RecompFrontend patch 0017 (the Rage Wars port's 0016)
adds `RT64Context::update_screen_held()`: it shows the last frame again with
the UI drawn over it. `OwnViewContext::update_screen` (`own_view.cpp`) calls
it while the screen is held. Tested by stopping the joiner (SIGSTOP) for 4 s
in a two-player match: the host showed "Waiting for player 2..." over the
held frame, and once the joiner went on, the two stayed in sync (4319 frames,
all the same).

## 2026-11-13, round 201: netplay, each PC its own player's view

`src/netplay/own_view.cpp` (the Rage Wars port's idea, redone for this
game), through a wrapper around the renderer (`btga::netplay::wrap_renderer`,
`src/main/main.cpp`): in a session, just before each display list goes to the
renderer, this PC's player's view is drawn over the whole screen.

**How the game draws split screen** (display lists dumped from a two-player
Tank Wars match): the views are interleaved. For each of its draw buckets,
for each view, the main list (our buffer at 0x80C40000, round 161) calls the
view's viewport list in segment 1 (0x01000150 top half, 0x01000168 bottom;
0x01000138 the full screen; 0x01000080 is the frame's setup, no viewport),
loads the view's projection (G_MTX projection, 0x40 apart) and draws. The
second list then calls the overlay (in the level heap, 0x804Fxxxx): every
player's HUD in screen coordinates under the full-screen viewport; in two
player the two radars are stacked across the line between the views. Each
view keeps one player's vertical field of view, widened sideways to the
view's shape. The players' cameras are 0x250 apart from 0x80235F00, each's
viewport list at +0x118.

**What changes:**
- This player's view: its camera's viewport list (not the order the views
  come in: after a respawn the game drew the other view first, and the views
  swapped). Its spans (a viewport call to the next, or the end of the list)
  get the full-screen viewport list; its projections a copy in the spare end
  of the main list's buffer (+0x3F000) with the x column scaled back to the
  screen's shape: one player's picture.
- The other views' spans: still drawn, but under a scissor far below the
  screen (a small list in the same spare area that calls the view's own
  viewport list, then sets the scissor). Jumping over them broke the
  textures: the game sets an object's textures and modes only when they
  differ from the last object's, so later views needed what they set.
- The HUD (rectangles outside the spans), only while the match plays (the
  state at 0x802195C8 is 7; func_800A8690 sets 5 for the pause menu, which
  is left as it is): each rectangle is the view's its middle lies in;
  another player's are left out; this player's are grouped into widgets
  (rectangles within 6 pixels of each other: a box and its icon, the radar
  and its dots, a line of text) and each widget moves as one to the same
  edges of the screen it was near in its view, kept on the screen. The line
  between the views goes.
- Every changed word is put back right after the renderer's send_dl (RT64
  reads the whole list there), so the game's memory (the overlay is in the
  level heap) is never left changed.

The desync check now also leaves out the depth buffer (0x803DA800-0x80400000),
which the renderer writes back and which differs once each PC draws its own
view; nothing else differed.

**Tests** (copies on one machine, each on its own display):
- Two-player Tank Wars: each PC its own tank full screen with its own HUD
  (radar, weapons, health, messages), through respawns and Change Tank: 4,045
  and 4,055 frames the same on both.
- The pause menu: whole on both (4,447 frames the same).
- Four players (four copies, the game at its original resolution): Convoy
  with four humans, each PC its own quadrant's view and HUD: 5,231 frames
  the same on all four; a one-player campaign mission with four connected,
  to the Victory screen: 5,594.
- `BTGA_SHARED_SCREEN` keeps the game's split screen (testing).

Not tried: three players (a full-width view and two quadrants; the same
code, by the viewport lists).

## 2026-11-13, round 200: netplay security check; the Start's settings held to the Welcome's

Checked against the Rage Wars port's security review (its round 173), item by
item, in `src/netplay/`: no Controller Pak data exists online (no pak on any
port, `get_accessory`; its packet types are gone, unknown types ignored); a
joiner's id never passed on; the host takes a port's reads only from its
player; reads only for unplayed sweeps at most 256 ahead, hashes only at
their marks; the stick finite and in range, buttons 16 bits; the host's
settings made sane; nicknames (letters, digits, `'!?.,:()_-`, no spaces,
12 at most), version labels, lobby names and chat (printable ASCII, 255 at
most) cleaned on every PC, and recompui escapes all text it shows; chat
rate-limited; STUN, join code and token, UPnP and the HTTP fetch checked as
there; peers' chat text and names never written to the log.

**Fixed (also open in the Rage Wars port):** a joiner accepted the settings
in the host's Welcome, but took the ones in its Start unchecked, so a host
could show "Cheats: none" and start with cheats on (only from the game's own
list, values the menus offer). Now the Start's settings must be the
Welcome's (`same_settings`), or the join fails: "The host's settings changed
after you joined."

**Hostile-peer test** (a Python script as a joiner against a hosting copy):
500 garbage packets of random sizes; a Hello whose name had markup, a
newline, an escape sequence, bytes 0x7F-0xFF and a right-to-left override
(shown as "bevilb31"); Ready, which started the session; inputs with NaN,
infinite and 1e30 sticks, all buttons, odd answer values, reads claiming the
host's port and reads at 0xFFFFFFF0 with count 0xFFFFFFFF; chats with markup,
control characters, 256 bytes, random bytes and claimed lengths of 300 and
0xFFFFFFFF; floods of 30 chats; 3,000 random packets with a valid header.
The host kept running, took 12 chats (the limit), showed only cleaned text,
and dropped the player 20 s after its input stopped. A fake host sending a
Welcome without cheats and a Start with Invincibility: the joiner refused.
A normal join afterwards: unchanged.

## 2026-11-13, round 199: the Netplay screen, join codes, chat

The owner deployed `tools/matchmaker` to Cloudflare:
https://btga-match.wootbeer.workers.dev answers, and is the build's
`kMatchmaker`.

**Launcher:** our own launcher menu now (`launcher_init` in
`src/main/main.cpp`): the library's default entries, with **Netplay** after
Start Game when netplay is built in (`btga::netplay::kLauncherEntry`).

**Netplay screen** (`src/netplay/online_menu.cpp`, the Rage Wars port's,
without its Unlock Everything, Load Profiles and update check): your name;
Host a game (UDP port, 47100 by default; input delay, Auto or 1-8 reads;
Public and the lobby's name); Join a game (a join code, or an address, or a
public game from the list, refreshed every 15 s); the lobby (the join code,
who's in and ready, Start, Cancel, how others reach this PC, the settings
for everyone). The joiner is shown the host's settings and input delay
before joining. Saved in online.txt in the config folder.

**In a session:** the menu's Netplay tab (players, ping, input delay, the
session's settings, Leave Game, which restarts the game on the Netplay
screen with `--netplay`); the Cheats, Hacks and Mods tabs hidden; messages
over the game ("Waiting for player 2...", a player gone, a desync).

**Chat** (`src/netplay/chat.cpp`): T opens it in a session (T isn't bound
in the game by default), Enter sends, Escape clears then closes, Ctrl+V
pastes; while it's open this PC's player sends no input (`controller_read`)
and the keys reach neither the game nor the menus (an SDL event filter).
Text is printable ASCII, 255 at most, and recompui escapes what it shows, so
markup in a message or name is shown as text. Each PC allows ten of its own
in 30 s; every PC drops more than twelve of a player's in 30 s.

**A desync from the runtime's dummy framebuffer**
(`lib-patches/N64ModernRuntime/0004`): before the game starts the runtime
points the screen at 0x80700000, and the renderer draws there; with round
150's level heap in the upper 4 MB that's game memory, and a renderer
running behind (the host's window slow to start) drew there after the game
had started: memory 0x80700000-0x8074FFFF differed from frame 37 and the
check reported a desync at read 840. The dummy framebuffer is now at
0x80E00000, above everything the game and our code use (mods start at
0x81000000).

**Tests** (two copies, each on its own display and config folder):
- The live Worker: a join code (VDAK9E) for the host, its public game in
  the joiner's list. Joining by code can't finish in this sandbox: no UDP
  reaches a STUN server, and the Worker rightly takes no documentation-range
  local address (192.0.2.2), so it offered only the sandbox's outside
  address. Joined by address instead.
- Host, join by address, the settings prompt, Start (Auto chose 2 reads at
  a 44 ms ping): 1,175 and 1,188 frames the same.
- Chat both ways during the intro, one message with markup and an
  ampersand (shown as typed); a name typed with `<b>` arrived without it.
- The Netplay tab; Leave Game (the host restarted on the Netplay screen, its
  public game closed; the joiner was told and played on alone).
- A session without the sync test, 90 s: no desync reported (the memory hash
  is compared every 120 reads).

## 2026-11-13, round 198: netplay, a two-player match over the network

The Rage Wars port's netplay (wootbeer/trwrecomp `src/main/netplay.cpp`,
its rounds 134-185) ported to `src/netplay/session.cpp`, still reached only
through `include/btga_netplay.h`. Started for now by testing switches:
`BTGA_NETPLAY=host:<udp port>` / `join:<address>:<udp port>`
(`BTGA_NETPLAYERS`, `BTGA_NICKNAME`, `BTGA_NETDELAY`); the launcher screen,
join codes on screen and chat on screen are next.

**How it plays:** both PCs run the game in deterministic mode. At each sweep
of the game's controller reads (`osContGetReadData`, port 0's call) this
PC's player's read (its own controls and mouse, as player 1's) goes out for
the sweep 3 on (the input delay; Auto or the host's), and every port's read
for this sweep comes back, waited for if need be; the other ports get them.
A hash of the game's memory every 120 sweeps finds a desync. Online, every
session port reports a controller and none a pak (`get_connected_device_info`,
`get_accessory`), and this PC's controls are its own player's.

**Left out of the port:** Controller Pak sharing (Rage Wars had it off too).
Online nobody has a pak, so nothing is read from or written to anyone's
saves, and no pak data goes over the network. The game's "No Controller Pak
found" prompt is answered by itself: when its text pointer (0x8011F834)
becomes "No Controller Pak found" or "Still no Controller Pak found", player
1 presses B (Play Game Without Saving) 15 sweeps later, decided from game
memory at the same sweep on every PC.

**Security, as in the Rage Wars port (its round 173):** a joiner is known by
an id only it and the host have (never passed on); the host takes a port's
reads only from that port's player; reads only for sweeps not yet played and
at most 256 ahead, hashes only at their marks; every value from a peer made
sane (buttons 16 bits, stick finite and in -1..1, the host's settings ones
the menus offer, the input delay 1-8, ports and player counts in range);
nicknames, version labels and chat text printable ASCII and short; chat
rate-limited per player on every PC; STUN answers only from the servers
asked; the join code and token checked; UPnP and the HTTP fetch as there.

**Settings that split the games** (each changed on its own in a replay of the
round 197 recording, compared with the sync test):
- Change what the game does, so the host's for the session
  (`src/netplay/settings.cpp`, sent in its Welcome and Start, shown to the
  joiner): Draw Distance (from frame 515, the level start), the aspect ratio
  (the widened culling; held with the runtime's aspect ratio override,
  `lib-patches/N64ModernRuntime/0003`, and the game's widen factor is the
  host's window's), every cheat and hack.
- Off for everyone online (the owner's call): sound packs and every other
  mod (`recomp::mods::disable_all_mods_unsaved`, patch 0002, mods.json
  untouched), the BattleTanx 1 sounds, Sound Effects Reverb, extra sound
  channels. The BattleTanx 1 sounds changed the game itself: from the level
  start the tanks' memory differed and the burning wreck's flames looked
  different, so the sounds touch the game's random numbers.
- Each player's own: Fog (only the fog word in the two start display lists,
  0x80157E80-0x80158080, now left out of the hash), volume, frame rate (both
  hashed the same as the recording), and the rest of the picture and
  controls.

**Tests** (two copies on one machine over 127.0.0.1, each on its own X
display and config folder, the joiner's settings all different: fog on,
aspect Original, Draw Distance Far, BattleTanx 1 sounds and reverb on, Rapid
Fire; the host's Infinite Tank Bucks):
- The host keying into mission 1: 2,439 frames the same on both; the joiner
  was told the host's settings (Draw Distance Original, Expand, Infinite Tank
  Bucks) and its own fog showed on its screen only.
- A two-player Tank Wars match, each player confirming their own panel
  (Team Align: two humans, blue and green), both driving and firing, kills
  on both: 3,917 frames the same; the pak prompt answered by itself.
- The round 197 recording replayed outside a session: the same as before.

**Join codes:** `tools/matchmaker` (the Rage Wars port's Cloudflare Worker,
renamed `btga-match`), to deploy on the owner's account; the game asks
https://btga-match.wootbeer.workers.dev (`kMatchmaker`; `BTGA_MATCHMAKER`
overrides). Until it's deployed, hosting says there's no code and players
join by address.

## 2026-11-13, round 197: netplay groundwork, a deterministic game

Netplay (as in the Rage Wars port, wootbeer/trwrecomp rounds 132-185) runs
both PCs' games in lockstep and sends only controller reads, so given the
same reads the game has to do exactly the same thing on every PC, however
fast each runs. This round gets there, behind testing switches only.

**Kept apart** (so a build can leave it out, e.g. Android): everything is in
`src/netplay/`, reached only through `include/btga_netplay.h`, whose
functions are empty inline stubs when the CMake option `BTGA_NETPLAY` (on by
default) is off. With it off, the netplay sources and the runtime patch are
left out (checked: a `-DBTGA_NETPLAY=OFF` build compiles).

**The runtime's deterministic mode**
(`lib-patches/N64ModernRuntime/0001-deterministic-mode.patch`, the Rage
Wars port's 0004, one hunk redone for this runtime's display-list thread):
`ultramodern::set_deterministic(true)`, before the game starts. Events from
the runtime's own threads (retraces, RSP and display list completions,
controller reads, DMA) reach the game only when all its threads wait, in a
fixed order; with nothing pending, the game's time moves on one retrace,
paced to the host's clock but never skipped. The CPU counter is retraces x
the count rate, and queued audio drains a retrace's worth per retrace. Off,
nothing changes.

**This game's busy-wait loops** (rounds 47-65, 188): they never wait, so in
deterministic mode the game hung at the first one (`func_800A1384`, the
main thread spinning for the audio thread, and every hook call after 2 ms of
spinning advanced a whole retrace, by the host's clock). In deterministic
mode `btga_yield_via_priority_drop` counts calls instead: every 64th call
stands in for every thread waiting (`wait_for_external_message_timed`, which
the mode turns into its idle point), and the hand-off to other threads runs
on every call as before. Outside the mode, unchanged.

**Sync test** (`src/netplay/sync_test.cpp`, from the Rage Wars port's):
`BTGA_SYNCTEST=<file>` turns the mode on and writes, each frame (the frame
clear), the retrace count and a hash of each 64 KB of the first 12 MB (the
game's 8 MB and our sound heap at 0x80800000; not our draw item pool and
display lists from 0x80C00000). `BTGA_SYNCDUMP=<frames>` saves that memory
at those frames; `tools/sync_compare.py` finds the first frame and chunks
that differ. Left out of the hash, found with it:
- the runtime's host pointer in each of the game's five OSThreads
  (0x80217070, 0x8021BA00, 0x8021BBB0, 0x80222988, 0x803ADA90, 8 bytes each;
  the only words that differed through the first 515 frames);
- the three framebuffers, 320 x 240 x 2 bytes from 0x80000400 to 0x80070C00,
  which the renderer writes back with dithering that differs from run to run.

**Input record and replay** (`src/netplay/input_record.cpp`):
`BTGA_INPUTREC=<file>` writes every controller read the game gets (each
port's, after the controls and the mouse stick; `src/main/main.cpp`'s input
callback now goes through `btga::netplay::controller_read`), and
`BTGA_INPUTPLAY=<file>` gives the game those instead.

**Results** (sandbox):
- Two boots with no input: 4,551 frames (intro, title, attract demo) the same.
- A run keyed through the menus into mission 1, driving, turning and firing
  (10 kills), recorded, then replayed: 2,885 frames the same, the same last
  picture.
- A normal boot (no switches): no deterministic mode, plays as before.

**Next:** the two-player session over the network (the Rage Wars port's
`netplay.cpp`: each PC's read sent for a sweep a few reads ahead, the other's
waited for, a memory hash compared every few seconds). Things that change
the game and so must come from the host: cheats and hacks, likely Draw
Distance; sound packs and the BattleTanx 1 sounds change sound data in
memory (the hash would need them alike or left out).

## 2026-11-13, round 196: 0.1.11

Version 0.1.11 (`version_string` in `src/main/main.cpp`). PC and Linux; the
Android branch gets it with the Android update.

**Release scan:** no testing switches or debug prints left from rounds
190-195 (the probes in `interpolation_ids.cpp` were removed), one new lib
patch (rt64 0023), and no ROM, ROM-derived or Lossless Scaling files
tracked.

**New since 0.1.10:**
- Buildings no longer flicker with an extended Draw Distance: RT64's
  simulated N64 depth clip is off (round 193, GitHub issue 7). Not seen by
  the owner since; to confirm with the reporter.
- The Annihilator boss's turret and guns no longer flicker when it fires
  with frame interpolation on (round 195, GitHub issue 4). Checked by the
  owner on the White House mission.
- A turn margin on the view cone for in-between frames, so the ground and
  objects at the screen's sides don't pop in while turning fast (round 192).

## 2026-11-13, round 195: the Annihilator's guns keep their interpolation IDs when it fires

**Report** (GitHub issue 4, reopened): the Annihilator's turret and guns
flicker briefly when it fires. Round 190 couldn't reach it.

**Reaching it:** it's the boss tank type `TANK_BOSS_A` (index 12 in the tank
table at `0x80122E30`, 0xD0 apart; a tank's type is the word at +0x98 of its
object, its x / z at +0x8 / +0xC). The Level Select cheat opens every
mission on the map; Washington DC - White House is 8 presses right. It
parks at (0, -1079) behind the barricades, so a temporary probe moved the
player in front of it once the drive stopped at the barricade.

**Cause:** unlike other tanks, the boss is drawn from the object loop
(`func_800A1FDC`, round 156) as one object: hull and turret (tank IDs), a
flash part (tank + 5) only while it fires, then its two side guns, both
built in a scratch matrix in the stack (0x8021B540). Those got the object
loop's IDs: the part's order among all the object's parts, given only while
the part count is the same as in the two frames before. So when the flash
part came and went, the guns had no ID for a frame or two (automatic
matching), then came back shifted by one, each gun named as the other had
been: RT64 blended each gun toward the other. Logged per frame: 4 parts
(guns `object + 4`, `+ 6`) without firing, and 5 with it (guns AUTO, then
`+ 6`, `+ 8`).

**Fix** (`src/game/interpolation_ids.cpp`): in an object-loop draw that has
queued a tank's hull or turret, such stack-matrix parts are named by that
tank, in their order among themselves: tank + 9 + 8k (odd, clear of the
hull 1, turret 3 and the extra parts' 5, 7 and 11 + 8k). The hull's Mtx is
queued again in the draw (for the decal, keeping the hull's ID), so a Mtx
already named this frame is skipped before counting. Logged again: guns at
tank + 9 and + 17 on every frame, firing or not (400 frames, none
automatic). Objects with no tank in their draw are unchanged, and other
tanks aren't drawn this way.

**Owner's test** (Windows, White House): looks right, no flicker seen.

## 2026-11-12, round 194: Draw Distance's far plane and distant tank models checked (no change)

**From the BattleTanx port** (wootbeer/btrecomp, commits 1f22e9d and
617ec4b), where its Draw Distance (ported from here) had two problems:

1. **The far plane and fog didn't follow the setting** there: its scene
   function rebuilt the projections only when the distance differed from
   a copy, and the level start stored both from one register.
   Here: the gameplay projection reads `0x8023A060` directly
   (`func_800A72C0` at camera setup, `func_800A7664` when the governor
   `func_80099FE8` changes it; the governor only touches values under 5000,
   so Far and above are built once, at camera setup). Logged with a gdb
   breakpoint on `guPerspectiveF` in mission 1: Original builds far 3400 and
   then 3450, 3500 ... as the governor raises it; Far builds 10200 (3 x
   3400; 10150 and 10100 as the governor trims under 20 fps in the sandbox).
   So Far does move the far plane and the fog. Doesn't apply.
2. **Distant tanks lost their textures** there: past 1700 units tanks use
   an untextured model, which the fog used to hide.
   Here: the tank drawer `func_800AE184` (and `func_800AE4D0`) also pick
   models at squared distances 300 / 1000 / 1700 (floats at `0x80072EE8` and
   `0x80072EF8`; data at RAM 0x80070000 + ROM offset). With all three
   tank thresholds forced to 1 (temporary), every tank used its farthest
   model: simpler (a plain turret) but textured, decal included. So distant
   tanks just get less detailed, as on the N64. Raising the thresholds would
   only cost draws. No change.

## 2026-11-12, round 193: RT64's simulated F3D depth clip off

**From the BattleTanx port** (wootbeer/btrecomp, commit 0c79066, its lib
patch 0011): distant scenery flashed at the fog line while driving, with
interpolation off and in Original too; it now matches an emulator.

**Applies here:** the game sets the same fog, `gSPFogPosition(995, 1000)`
(the 0x64009D00 word at 0x8007A688, `btga_fog_word` only zeroes it when Fog
is off), and RT64's `RasterPS.hlsl` still discards every pixel past depth
1022/1024 (`simulateDepthClipF3D = true`, copying F3D's clipping; the game
runs F3DEX 2.07). At 0.998 the fog is only about 60% thick, so distant
scenery was cut while still visible, and small camera moves took it back and
forth across the cut; with Fog off the cut was a sharp edge. Rounds 115-117
found the same interaction (and round 117 doubled the far plane and re-fit
the fog), but round 122 traced that flicker to RT64's Expand decomposition
(patch 0001) and the workaround didn't stay; the clip itself was never
changed. This also may be part of issue 7 (buildings flickering with an
extended draw distance).

**Change** (`lib-patches/rt64/0023-no-f3d-depth-clip.patch`):
`simulateDepthClipF3D = false`, with a comment why. No other patch touches
`RasterPS.hlsl`. Distant geometry now fades fully into the fog (up to the
far plane, which the game sets at its draw distance) instead of being cut
0.2% short of it. This follows emulators rather than the N64's microcode
quirk.

**Checked:** the configure resets RT64 and applies every patch with the new
one (the stamp changed); a clean copy of RT64 with all patches applied
matches the working tree. The game builds (the shaders rebuild) and mission 1
plays; at Map Edge with Fog off the far scenery draws cleanly to the
horizon, nothing new appears. The owner needs `cmake -S . -B build` (or the
usual configure line) before building.

**Owner's test** (Windows, after round 194): the building flicker on the
Houses of Parliament mission (issue 7; seen before at Framerate Original
too, so not interpolation) didn't show this time. Most likely this round:
the flickering building sat at the fog line. To confirm with the issue's
reporter in the next release.

## 2026-11-12, round 192: a turn margin on the view cone, for in-between frames

**From the BattleTanx port** (wootbeer/btrecomp, commit 558ae85): ground
popped in at the left and right screen edges while turning at higher frame
rates. The game culls each frame against the angle it's about to draw, with
almost no room to spare; RT64's in-between frames turn the camera part of
the way to the next game frame but draw the newer frame's objects, so the
side the camera turns away from showed ground that frame hadn't drawn, until
the next game frame popped it in. The original game never shows an angle it
didn't cull for. Not reported here, but it's the same mechanism (round 98's
cull factor k at camera+0x168: 2.29 for 1 player, 1.12 for the 2-player
halves), and it may be what issue 7's reporter sees as buildings flickering.

**Change** (`src/game/widescreen.cpp`, `btga_widen_cull`): the full-width
views' k is divided by `kTurnMargin` = 1.3 as well as the Expand factor, in
Original too (the Expand factor is then 1). About 8 degrees more per side,
more than one game frame of turning. 4-player quadrants keep the game's cone
(RT64 doesn't widen them either).

**Safe:** the cull record (`0x802194B4`, stride 0x28) is read by the drawing
code (`func_800AA..`-`func_800AF..`: scenery cull, model drawers) and by
`func_80097EE4` / `func_80097FB4`, which read only the camera position (+0x0,
+0x4); k scales the direction fields, so only what's drawn changes.

**Measured** (sandbox, Expand, Original Draw Distance, temporary probes;
margin 1.0 against 1.3):
- 1 player, mission 1, driving and turning: mesh draws peak 722 / 729 of
  2,288, main list 0x5C20 / 0x5F48 of the 0xADE0 cut-off.
- 2 players (Tank Wars, round 191's 4-port setup): 638 / 653, 0x51B0 /
  0x5A78.
- No limit hit; both runs played normally (the 1.3 run finished mission 1).

The popping itself can't be shown in the sandbox (it can't run faster than
the game). Owner's check: turn left and right at Display rate and watch the
bottom corners; raise the margin a little if fast turns still pop.

## 2026-11-12, round 191: 4-player display lists checked (BattleTanx's freeze doesn't apply)

**Request:** BattleTanx (wootbeer/btrecomp, issue 1, commit 944460f) froze
in 4-player matches: its main display list buffer (0x8000) has no length
check, a 4-player frame used ~0x5660, its interpolation tags pushed it to
0x81B0, and it overran into the next buffer (the frames' start lists), so
the two frames' lists called each other and RT64 looped (10 GB+ on D3D12, a
crash on Vulkan). Check Global Assault, change nothing if it has room or
checks the length.

**Frame slots** (`func_80079CB8`, graphics state 0x801293E0 + 0x90 + 0x10 *
slot, two slots):

| Field | List | Game's buffer | Size |
|---|---|---|---|
| +0x0 | start list | 0x80157E80 + 0x100 * slot | 0x100 |
| +0x4 | main list | 0x801420C0 + 0xAEE0 * slot | 0xAEE0 |
| +0x8 | second list | 0x801418C0 + 0x400 * slot | 0x400 |
| +0xC | Mtx pool | 0x801298C0 + 0xC000 * slot | 0xC000 |

**Length checks:** the main list's writers, the draw walker `func_8007B65C`
and the sprite walker `func_8007B8EC`, stop at base + a cut-off (0xADE0,
0x100 short of the end). Since round 161 both main lists are 0x40000-byte
buffers at 0x80C40000 at every Draw Distance, with the cut-off 0xADE0 at
Original and 0x30000 above it; our tags stop 0x400 before the cut-off
(`btga_interp_matrix_load`). So past the cut-off there are 0x35000 bytes
(Original) or 0x10000 (extended) for what follows.

**Measured** (sandbox, temporary probes: four ports reported connected and
port 1's input mirrored to all four, so PLAYERS 4 and four human players;
Tank Wars, Convoy, Arizona - Truck Stop; the main list sampled at the
walkers' ends):
- Original Draw Distance: peak 0x8810 with our tags, 0x63E8 without (tags
  about +40%), under the 0xADE0 cut-off.
- Map Edge: peak 0xE130, inside the 0x40000 buffer and under the 0x30000
  cut-off (it would have passed the game's own 0xAEE0 without round 161).
- Mtx pool: peak 0x2C40 of 0xC000.
- Memory over 3 minutes of a 4-player match at Map Edge: 727 to 736 MB,
  level; the match kept running.

**Result:** no change. Global Assault's main list is bigger, its writers
check the length, and it already has round 161's larger buffers. No
CHANGELOG.md in this repo; the round is logged here.

## 2026-11-12, round 190: building flicker and the Annihilator (not reproduced)

**Reports** (GitHub): issue 7, some buildings flicker in plain sight with an
extended draw distance, especially on the Europe maps; issue 4 reopened, the
Annihilator's turret and guns flicker briefly when firing. Both most likely
with frame interpolation on.

**Annihilator:** not reachable here: it isn't in mission 1's Change Tank list
with All Tanks All Levels on, Tank Wars has no tank select, and the Hacks
code only renames "Tank Boss A". Checked the likeliest cause instead, a
tank building its hull or turret matrix twice in a frame when firing (only
extra parts get an ID per copy; a second hull/turret Mtx would share the
ID, and `id_for` drops a shared ID to automatic matching): driving and
firing the Rattler, Goliath and M1A1 in mission 1, 0 of about 460,000
hull/turret queues hit an ID already used that frame. So it's specific to
the Annihilator's model.

**Buildings** (Tank Wars, Paris - Eiffel Tower, Very Far and Map Edge, fog off;
the sandbox needs Framerate Manual 60, since Xvfb reports refresh 0 and
Display then makes no in-between frames):
- Standing still at six headings: no buildings change between frames.
- Draw limits: mesh items peaked at 1,303 of 8,192 (round 161's pools).
- Interpolation IDs: almost every loaded matrix has an ID (at most 71 per
  100 frames left automatic), and none of 11,000-15,000 tagged loads per 60
  frames jumped more than 400 units under the same ID (the matrices are
  world transforms, so a standing building's doesn't change), apart from the
  tanks moved to their spawn points at the start.

Not found. Needs the reporter's map, Draw Distance, Fog and Framerate
settings, ideally a clip. Round 115's mechanism (RT64 discards depth past
1022/1024; the game's fog hides that edge) remains a candidate with Fog off.

## 2026-11-10, round 189: 0.1.10

Version 0.1.10 (`version_string` in `src/main/main.cpp`). PC and Linux; the
Android branch gets it with the Android update.

**Release scan:** no testing switches or debug prints left from rounds
187-188 (round 188's frame counter in ultramodern's osViSwapBuffer was
removed; the runtime's working tree is clean), no lib patch changes since
0.1.9, and no ROM, ROM-derived or Lossless Scaling files tracked.

**New since 0.1.9:**
- The game's main thread sleeps while it waits instead of spinning a CPU
  core: about 3% of a core instead of 90%+, for battery life on handhelds
  such as the Steam Deck (round 188, GitHub issue 6). Played by the owner on
  Windows.
- Lossless Scaling frame generation: every shader input holds a real image
  and the scene-cut thumbnail's view is legal, so it no longer relies on
  the driver tolerating either; frames unchanged (round 187).

## 2026-11-10, round 188: the main thread no longer spins while it waits

**Report** (GitHub issue 6, Steam Deck): battery life is short for a retro
game: 1h38m from 46%; with the GPU at 200 MHz and a 3 W TDP limit, a bit
over 2 h, and then it can't hold 60.

**Found** (sandbox, per-thread CPU with `top -H`): the game's main thread
("Game 2") used 93% of a core at all times, title screen included. gdb put
it in the polling loops hooked in rounds 49-65 (`func_8009D3A4` calling
`func_80079FF0`, `func_8007A0A0`, `func_8007A818`), whose hook,
`btga_yield_via_priority_drop` (`src/main/scheduler_workaround.cpp`),
drains the external messages and hands off, then returns at once: the loop
called it back to back. On the N64 the CPU spun there too; on a PC or a
handheld that's a core at full power.

**Fix:** what those loops wait for is set by another game thread, which only
becomes ready when an external message (VI, AI, SP...) is delivered; the
hand-off already lets any thread that's ready run. So once back-to-back
calls (under 1 ms apart) have gone on for 2 ms, each further call first
sleeps until the next external message arrives
(`ultramodern::wait_for_external_message_timed`, at most 1 ms), then drains
and hands off as before. Shorter runs never sleep: `func_800A1384`'s inner
copy calls the hook up to 32 times in a normal pass (round 53), and a flag
the hand-off clears is seen at once. (The first version slept from the
second back-to-back call, which could have added up to ~31 ms to that
copy; it measured the same, but this can't.)

**Result** (sandbox, frames swapped per second counted in osViSwapBuffer
over 5 s windows, through boot, menus and a Tank Wars match): before, the
main thread at 90-93% of a core, 30 frames a second; after, 3.4%, 30 frames
a second, the same windows within a frame. The game boots, goes through the
menus and plays a match as before. Untouched: the hook still drains every
message and hands off on every call (the round 52 and 65 fixes), and
nothing else (the heap, round 150; the other crash fixes) involves it.
Played by the owner on Windows afterwards: fine. The rest of the sandbox's
CPU use is lavapipe drawing on the CPU, which a real GPU does instead.

Also worth telling Deck players: RT64 draws every in-between frame at full
resolution, so Framerate Original (the game's own rate) instead of Display,
and a lower resolution or no MSAA, cut the GPU's share.

## 2026-11-10, round 187: lib/lsfg's two Vulkan validation faults

**Found by:** Concept of Love (JSRF), which took lib/lsfg as it is, ran it
under the Khronos validation layer on lavapipe with a player's
Lossless.dll.

**Faults** (both lsfg-vk's, kept by our port):
- Gamma's and Delta's first pass has no level before it, so its optional
  sampled-image bindings (`optImg`, `optImg1-3`) were written with a null
  view, and every dispatch then used them (VUID-VkWriteDescriptorSet-
  descriptorType-02997, VUID-vkCmdDispatch-None-08114). That needs
  `nullDescriptor` (VK_EXT_robustness2), which the device doesn't enable;
  Direct3D, Lossless Scaling's own API, allows null views. The shader
  skips those bindings (firstIter in its constants), but Vulkan still wants
  a valid image there.
- The scene-cut thumbnail had transfer usage only, but every `Core::Image`
  makes a view (VUID-VkImageViewCreateInfo-image-04441).

**Change** (lib/lsfg): such a Gamma or Delta binds a blank image of its
own size (RGBA16F) instead, cleared to zero on its first dispatch
(`Utils::clearImage`), which is what a Direct3D null view reads as. The
thumbnail is SAMPLED too.

Checked in Concept of Love's sandbox: generated frames of a moving textured
picture are byte-identical before and after, quality and performance at 2x
and 3x, and the validation layer reports nothing. lib/lsfg is identical in
both repos again (apart from README.md and rt64/).

## 2026-11-09, round 186: 0.1.9

Version 0.1.9 (`version_string` in `src/main/main.cpp`). It's PC only; the
Android branch gets it next.

**Release scan:** no testing switches or debug prints left from rounds
171-185 (the two `getenv` switches in the source predate 0.1.8), and no ROM,
ROM-derived or Lossless Scaling files tracked. Lib patches new since 0.1.8:
RT64 0022 (frame generation), plume 0005 (Vulkan memory model),
RecompFrontend 0016 (Graphics API option); applied to clean copies of RT64,
plume and RecompFrontend, all patches reproduce the working trees exactly.
The Windows package now also ships lsfg-vk's, DXVK's and the SPIR-V headers'
license notices (`tools/package-windows.ps1`).

**New since 0.1.8**, confirmed by the owner:
- The Rattler's cannon stays on its hull at higher frame rates (rounds
  171-173).
- Sound Channels option (round 174).
- The grenade's bounce plays again with BattleTanx 1 Sound Effects on
  (round 175).
- Graphics API option (round 176).
- Lossless Scaling frame generation, from the player's own Lossless.dll:
  2x/3x/4x, Quality/Performance, screen changes shown without morphing, and
  frames paced by display refreshes (rounds 176-184). It adds about one game
  frame of input delay; fast turns still smear around the tank, as in the
  Lossless Scaling app.
- BattleTanx 1 Sound Effects: exact pitch for nine effects and one more
  effect, INSTR_0028 (round 181).
- Sound packs: custom sound effects as mods, see SOUND_PACKS.md (round 185).

## 2026-11-09, round 185: sound packs

**Request:** custom sound packs, like texture packs, so players can use
whatever effects they want; the BattleTanx 1 option stays. Music is out of
scope (players can play their own).

**Format** (`src/main/sound_packs.cpp`, its header comment is the spec):
- A .zip in the mods folder (no mod.json needed; named after the file), or a
  folder with a mod.json like any mod, holding `btga_audio.json` (marks it as
  a sound pack) and `sfx/BANK_00_INSTR_xxxx.wav/.ogg/.mp3`, N64SoundListTool's
  names (xxxx = the effect's index in the sound table, hex, 0000-004B).
- Packs are a mod content type (`btga_audio.json`) with a "zip" container,
  so they're listed in the Mods tab with on/off toggles. They apply when the
  game starts (after the BT1 option, before the game reads its sound table);
  where two replace one effect, the one higher in the list wins.
- `btga_audio.json` overrides, all optional: `semitones` (fractions too),
  `volume`, `loop_start`/`loop_end` (file samples).

**Speed:** N64SoundListTool writes all of this game's effects at 22,050 Hz
(read from its source: the PtrTablesV2 bank reader sets 22050 and its game
list has no override for this game; it also labels BT1's 44.1 kHz samples
22,050). So a file plays relative to that: at 22,050 Hz, at the original's
speed. Files are resampled (windowed sinc) to that, so none plays faster
than the original did (the mixer's 2.0 limit), and the base note is the
original's (a BT1 shift on that effect is undone).

**Samples:** the game's sample player only decodes VADPCM (n_alAdpcmPull has
no raw 16-bit path), so each sound is encoded: `src/main/vadpcm.cpp` has the
encoder and decoder (moved from bt1_sounds.cpp) and a codebook designer (4
second-order predictors, generalized Lloyd from one least-squares predictor).
Re-encoding every effect resampled 3%, its codebooks score 28.1 dB against
the game's own 28.2 dB (Nintendo's tool).

**Loops:** only effects that loop in the game can loop (the bank has no room
for new loop structures). The loop is the manifest's, else the WAV's smpl
chunk or the Ogg's LOOPSTART/LOOPEND/LOOPLENGTH tags, else the whole file,
rounded to 16-sample frames. The loop state is the decoded frame holding
the loop start: checked on the game's looping effects (ga15, 37, 42, 75 match
exactly).

**Decoders:** WAV (8/16/24/32-bit PCM, 32-bit float, any channels, mixed to
mono), Ogg Vorbis (stb_vorbis from RT64's contrib, `src/main/stb_vorbis.cpp`),
MP3 (dr_mp3 0.7.2, `lib/dr_libs`, public domain / MIT-0).

**Tested** (sandbox): a zip of 76 tones and a folder pack of every format
(u8 11,025 Hz WAV with a manifest loop, 24-bit stereo 32 kHz WAV, float WAV,
48 kHz MP3 with semitones 3.5 and volume 0.5, 44.1 kHz Ogg with loop tags,
and a broken file). Both load; the folder pack, higher in the list, wins its
five effects and reports the broken file. Decoded, each comes out at the
expected pitch exactly (e.g. 700 Hz + 3.5 semitones = 856.9 Hz) at 29-36 dB,
with the expected loop points. In the menus and Tank Wars, the game reads
sample data from past the 8 MB ROM, where the packs' sounds are.

Confirmed on Windows by the owner: the test tone pack replaces the effects
in game.

For the Android update: the new sources are picked up by the glob; it needs
`lib/dr_libs` on the include path.

## 2026-11-09, round 184: Lossless Scaling frames paced by display refreshes

**Report:** screen transitions are right now, better than the Lossless
Scaling app. The turret still jitters at 2x, also with the display at
120 Hz; the app, run over the game (our RT64 mode, Original), jitters too
but much less.

**Why** (most likely; not reproducible here, the sandbox has no real
display): the swap chain is FIFO (vsync), and the generated frames were
presented on a timer (the game frame interval's moving average split
evenly). A timed present shows at whichever refresh comes next, and the
timer isn't locked to the display, so a present near a refresh's edge
stays up a refresh more or less than its neighbours. Even at 120 Hz, where
2x divides evenly, each game frame's four refreshes could come out 1+3 or
3+1 instead of 2+2. In a pan that fast (150 px per game frame) that's a
judder.

**Change** (RT64 present queue, patch 0022): where the device has present
wait (as RT64's own pacing uses), a game frame's interval is counted in
whole refreshes (moving average x refresh rate, rounded), split evenly over
the generated frames and the game frame, and each is presented again for
each refresh of its share, waiting for each present to show before the
next. When a newer game frame is already waiting, the game frame's
remaining refreshes are cut so no delay builds up. Without present wait, or
with fewer refreshes than frames, it's timed as before. At 144 Hz, 2x is
still 2.4 refreshes a frame and can't be even.

The sandbox runs 2x for 90 s without errors (timed path: no present wait).
The turret's smear in the generated frames is separate: Lossless Scaling's
motion estimate, not pacing.

## 2026-11-09, round 183: Lossless Scaling cuts from black; the turret clip

**Report:** two clips at 2x (round 180 or later): the screen changes, and
the turret turning.

**Screen changes:** cuts to the title screen (0.28) came out clean. Cuts
from black to a picture that's mostly black too still had a warped frame:
black to the 3DO logo (video frame 13) and black to Game Setup (388). Those
change the thumbnail's cells by only 0.03-0.09. `scene_cut()` now also
counts 0.02 or more as a cut when either frame's mean brightness is under
0.03 (nearly black). On the owner's clips that catches both, and game play
never comes near it: its darkest frame is 0.16.

**Turret clip** (60 fps recording, phase correlation of each frame with the
last): turning, the background moves about 70-76 px per displayed frame
at 1080p, 150 px (8% of the width) per game frame, in equal pairs
(generated, then real). So the generated frames are in the right place and
evenly spaced, apart from one repeated frame and some 64/72 px stretches.
What shows:
- The generated frames smear the tank's edges and the barrel, where the
  background comes out from behind the tank: Lossless Scaling has only the
  pictures, not the game's motion.
- 2x is 60 fps on the owner's 144 Hz display without variable refresh, so
  frames stay up 2 or 3 refreshes (13.9 or 20.8 ms) unevenly, which judders
  in a pan this fast. A recording can't show that. Suggested test: the
  display at 120 Hz, where 2x and 4x divide evenly.

## 2026-11-09, round 182: Lossless Scaling skips the frame after a cut too

**Report** (Windows, 2x): screen changes are better than before round 180
but not perfect. The tank turret's jitter feels worse.

**Cuts:** lsfg's `beta` pass reads the features of the last three real
frames (`alpha`'s outputs, frame count % 3), not two. The frames generated
after the frame following a cut still draw on the picture before it. Now
`lsfg::FrameGenerator::scene_cut()` is true for the cut frame and the one
after, and the RT64 side shows both without generated frames. It's in the
library so other hosts get it.

**Turret:** not from round 180. Measured on the owner's 60 fps gameplay
clips (recorded before Lossless Scaling, every second frame as the game's 30
fps, thumbnails built as the GPU blits them): the scene difference stays at
or under 0.05 through turret turns and driving, against the 0.15 threshold.
The one higher value, 0.115, was Windows' Alt-Tab overlay. So the cut check
doesn't fire in play, and nothing else in rounds 180-181 changes generation.
The barrel smear was reported before round 180: Lossless Scaling's motion
estimate is weak on thin rotating objects. Not resolved.

## 2026-11-09, round 181: exact pitch shifts for the BattleTanx 1 effects

**Request:** a contributor proposed five more pairs (N64SoundListTool names:
GA `INSTR_0013`/`0024`/`001A`/`001C`/`0028` = BT1 `SND_0019`/`0019`/`001C`/
`001E`/`0025`). Three were ours already, the owner kept bt15 for ga36 by ear,
and wanted firmer proof for ga40 = bt37 than listening.

**Method:** each BT1 sample, band-limited resampled by a ratio swept from 1.3x
to 6.5x (steps of 0.004), cross-correlated with the GA sample, normalised (1.0
is identical). ga40 against all 49 BT1 sounds: bt37 0.81, the next 0.18. Wrong
pairs score about 0.15.

**Finding:** every pair in the table peaks at exactly 12, 18 or 23 semitones
(match 0.58-0.995). Round 168 set shifts from the samples' length ratios,
which are off where one game trimmed the sound. Nine were wrong:

| GA | BT1 | was | exact |
|---|---|---|---|
| ga02 | bt00 | 28 | 23 |
| ga03 | bt01 | 11 | 18 |
| ga07 | bt32 | 23 | 18 |
| ga09 | bt04 | 20 | 18 |
| ga14 | bt23 | 13 | 12 |
| ga25 | bt27 | 19 | 18 |
| ga31 | bt12 | 19 | 18 |
| ga35 | bt35 | 25 | 23 |
| ga36 | bt15 | 19 | 18 |

The owner compared each (GA original, BT1 now, BT1 exact) and picked the
exact one every time.

**Done** (`src/main/bt1_sounds.cpp`):
- The nine shifts corrected.
- ga40 = bt37 added at 18 semitones (34 replaced effects).
- ga40's GA sample starts 4,672 BT1 samples (0.1 s) into bt37, which the
  owner heard as an odd start. A replacement can now skip whole ADPCM frames
  at the start; ga40 skips 292. The decoder starts there with no history.
- Follow-up: the owner was concerned the cut start would click. Measured
  by decoding what plays: the cut started with a step from silence (first
  sample 1,280), and its first frame, decoded without the frames before it,
  was off (1,280 where the whole sound has 83). The first 8 frames after the
  cut (128 samples, 2.9 ms) are now decoded with their history, faded in
  (raised cosine) and encoded again from silence when the option applies
  (`fade_in`). It starts at 0, the re-encode is within about 3% of the faded
  signal, and every sample after the fade matches the original.
- ga03's BT1 sample fades out sooner than GA's (GA's has a longer tail); same
  start, nothing to change.

**Mixer limit:** every shift went down except ga03 (11 to 18; round 168
measured it at 0.595, so about 0.89 now) and the new ga40. ga40 would need a
playback ratio over 0.71 to reach the mixer's 2.0, and the effects measured so
far play at 0.24-0.53. Not measured in game, since it isn't known what plays
ga40. The sandbox starts and runs with the option on.

## 2026-11-09, round 180: Lossless Scaling skips scene cuts

**Report** (video, Lossless Scaling): going from one screen to another
(menus, intro, cutscene cuts) shows a warping transition, where it should
just change. The owner doesn't want RT64's interpolation in front of it.

**Why:** LSFG makes frames between the last game frame and the new one by
estimating motion. When the new frame is another picture altogether, there's
no motion to find, and the generated frames morph one picture into the other.

**Done:**
- `lsfg::FrameGenerator::record_input()` also blits each frame into a 64x36
  thumbnail and copies it to host visible memory. `scene_difference()`
  averages it in 8x6 cells and returns the mean change from the previous
  frame's, 0 (the same) to 1 (black to white).
- The present queue already waits for the GPU after recording generation, so
  it reads the difference then. At 0.15 or more (`kSceneCutDifference`,
  `lib/lsfg/rt64/rt64_frame_generation.cpp`) the game frame is shown alone,
  with no generated frames, and the old picture stays up until it.

**Measured** (sandbox, lavapipe, the game at ~4 fps, so motion per frame is
about 7 times a real 30 fps's): still frames ~0.001; driving median 0.008,
95th percentile 0.085, one frame 0.29 on a sharp turn; the intro's cuts 0.17
to 0.29. At 30 fps gameplay should stay well under the threshold; if a fast
turn does reach it, that frame shows without generated frames (a one-frame
step), not a warp.

## 2026-11-09, round 179: back to round 177's frame generation

**Report** (round 178, 144 Hz, no FreeSync):
- Adaptive warped heavily ("like being on acid").
- 3x jittered and warped at times, where round 177's hadn't.
- 2x seemed better before; round 177 was better overall apart from 4x.
- For comparison, the owner had used the Lossless Scaling app with LSFG 3.1,
  fixed 3x, default settings.

**Done:** round 178's code is reverted. `lib/lsfg`, the RT64 patch, the RT64
side and the settings match round 177's last commit (eabdd6e): per-pass
buffers, timestamped generation, Adaptive and the Frame Rate rename are gone.
The setting is Lossless Scaling Multiplier again, 2x/3x/4x, default 2x.

Round 178 changed three things fixed modes go through, none of which should
have changed their result: per-pass constant buffers instead of ones shared
by timestamp, host visible *and* coherent buffer memory instead of either,
and measuring the game frame interval before the GPU work instead of after.
Not found which, if any, the owner saw. 4x's judder on a 144 Hz display
without variable refresh stands (120 fps on 144 Hz).

## 2026-11-09, round 178: Lossless Scaling Adaptive frame rate

**Report** (round 177, Windows):
- It builds and runs; 2x and 3x look great. 4x jitters and smears on a
  144 Hz display without FreeSync.
- Fixes on the way here:
  - `.gitignore`'s `[Ll]og/` had kept `lib/lsfg/dxbc/util/log/` out; it's
    excepted now.
  - MSVC's library doesn't bring in `<array>` and others through other
    headers as libstdc++ does, so `lib/lsfg/std_includes.h` is force-included
    into the lsfg targets.
  - The Load buttons' messages (`recompui::message_box`, a system box with no
    parent) could open behind the game. They're the frontend's info prompt
    now, as is Load BattleTanx ROM's.

**Why 4x jitters:** on a fixed 144 Hz refresh, 120 fps can only change on a
refresh. Four frames in five stay up for one refresh and the fifth for two:
a hitch 24 times a second. The smearing at 4x is normal: three guesses between
each pair of real frames.

**Adaptive** (the new default for the setting, renamed Lossless Scaling Frame
Rate: Adaptive / 2x / 3x / 4x): one frame per display refresh, each made for
the moment its refresh shows it.
- `lib/lsfg`:
  - Each generation pass has its own constant buffers
    (`ResourcePool::getPassBuffer`), with a timestamp that can be rewritten
    per frame (`setPassTimestamp`). They were shared by timestamp.
    `firstIter`/`firstIterS` stay 0 in them, as lsfg-vk's `getBuffer` leaves
    them.
  - `Buffer` memory must now be host visible and coherent; it took either.
  - `record_generate(cmd, timestamps)` makes frames at any points in time.
  - `lsfg_test` checks frames at 1/4, 1/2, 3/4, then 0.2 and 0.6, with 3 or
    9 passes. Both modes are within half a pixel, apart from performance
    mode's large-jump miss.
- RT64 side (`rt64_frame_generation.cpp`):
  - `record()` plans each game frame's frames from the refresh rate
    (`swapChainRate`, which RT64 reads from the monitor at start) and the
    averaged game frame interval. A running position steps one refresh at
    a time, in game frames. Each step before the game frame is a generated
    frame at that point; one within 0.05 of it shows the game frame itself.
  - At most 9 frames per game frame: 144 Hz down to 16 fps.
  - Frames are spaced one refresh apart.
  - Simulated: 144 Hz/30 fps averages 4.80 frames per game frame (4 or 5,
    evenly spaced across game frames); 60/20 gives 3.00, 144/20 7.20, and
    120/30 4.00.
  - 2x/3x/4x as before.
  - `recordFrame()` copies a planned frame, generated or the game frame.
    The present patch (0022) uses these.
- Checked in the sandbox (lavapipe, refresh forced, frame generation started
  once the game reached its intro so it isn't too slow to get there):
  - Adaptive planned 4 frames per game frame at "20 Hz", with the timestamps
    expected.
  - Showing only generated frames, the screen showed whole in-between frames.
  - Scene cuts and text appearing in one step smear, as in Lossless Scaling.
  - In the sandbox, Lossless modes slow the game to a few fps, so screenshots
    taken in the first minute show the black boot screen. Not a bug.

## 2026-11-09, round 177: Lossless Scaling frame generation

**Request:** round 176's plan, written so other ports and projects can take it
over easily, without costing speed. Input latency as low as possible.

**Library** (`lib/lsfg/`, README there):
- lsfg-vk v1.0.0's frame generation (MIT), reworked:
  - runs on the host's Vulkan device and records into its command buffer;
  - owns its images (no Linux file descriptors);
  - uses plain barriers, so `synchronization2` isn't needed.
- DXVK v2.6.2's DXBC compiler (zlib), trimmed to return SPIR-V.
- `include/lsfg/lsfg.hpp`, which knows nothing of RT64:
  - `load_shaders` reads the 48 shaders out of `Lossless.dll` (RCDATA
    255-302), translates them with lsfg-vk's binding renumbering, and caches
    them by the DLL's hash;
  - `FrameGenerator` covers creation, `record_input`, `record_generate` and
    `record_output`, with blits to and from any image;
  - `check_device` says whether the GPU has the features needed.
- `test/lsfg_test.cpp` (CMake option `LSFG_BUILD_TEST`) sends a square moving
  40 pixels a frame through its own device. On lavapipe, quality and
  performance modes put it within half a pixel of halfway in each generated
  frame. The performance mode alone missed a single 80-pixel jump: its
  coarser motion estimate, not a bug (lsfg-vk records the same passes).

**RT64:**
- `lib-patches/plume/0005-vulkan-memory-model.patch` enables
  `vulkanMemoryModel` where supported. The translated shaders declare the
  VulkanMemoryModel capability. `shaderStorageImageWriteWithoutFormat` was
  already on (plume enables every core feature).
- `lib-patches/rt64/0022-frame-generation.patch` adds
  `threadPresentGenerated()` to the present queue. It runs only for a new
  game frame when RT64 isn't interpolating, and not for repeats (same
  present ID, a paused game or a menu) or paused presents. It:
  1. draws the VI output into the generator's source image, copies it in and
     generates, in one submission;
  2. releases the workload mutex and notifies the present ID, so the game
     goes on;
  3. presents each generated frame, then the game frame (copied from the
     source), with RecompFrontend's draw hook (the menu) and the inspector on
     each. They're spaced evenly over the game frame interval (an average,
     ignoring gaps over 250 ms). The first one goes up at once, so the added
     delay is the game frame interval times n/(n+1).
- `lib/lsfg/rt64/rt64_frame_generation.cpp` (compiled into RT64 from our
  CMake) holds the settings (`RT64::setFrameGeneration`, any thread), the
  generator and its source image (rebuilt on a size change), and the timing.
  It reports why it isn't running (no DLL, not Vulkan, unsupported GPU) in
  `RT64::getFrameGenerationStatus()` and on stderr. It's off on macOS.

**Settings** (`src/main/frame_generation_config.cpp`, Graphics tab, carries over
to other RecompFrontend ports):
- **Frame Generation:** RT64 / Lossless Scaling, with a **Load
  Lossless.dll** button. The button translates the chosen file first (a
  wrong one gets a message and replaces nothing), then copies it to
  `<app folder>/lossless_scaling/Lossless.dll`, with the cache next to it.
- **Lossless Scaling Multiplier:** 2x / 3x / 4x.
- **Lossless Scaling Mode:** Quality / Performance.
- Choosing Lossless Scaling sets the Graphics API to Vulkan (from the next
  start) and Framerate to Original. Framerate is greyed out while it's on;
  the multiplier and mode while it's off.
- The flow scale follows Lossless Scaling's suggestion: 1 up to 1080p,
  1080/height above.

**Checked in the sandbox** (lavapipe):
- In Tank Wars, each game frame went out as 2 presents.
- With the game frame left out (a temporary switch), the screen showed whole,
  sharp generated frames.
- RT64 mode is as before.
- The options and button show on the Graphics tab.
- Not checked: Windows (clang-cl) builds, speed and smoothness on a real GPU,
  and the Load Lossless.dll dialog.

## 2026-11-09, round 176: Graphics API option; Lossless Scaling frame generation, first steps

**Request:** frame generation from Lossless Scaling as an alternative to
RT64's interpolation ("RT64 / Lossless Scaling"), using the player's own
`Lossless.dll`, with input latency kept as low as possible. Vulkan only, so
show RT64's Graphics API option (snprecomp already does). Android later, in
the Android chat.

**Graphics API** (`lib-patches/RecompFrontend/0016-show-graphics-api.patch`):
the frontend has the option (Auto, D3D12 on Windows, Vulkan, Metal on macOS)
but marked always hidden. Now shown; read once when RT64 starts.

**Lossless Scaling plan** (from lsfg-vk v1.0.0, MIT, the Linux Vulkan layer
GameHub uses on Android):
- The owner's DLL (SHA-1 7a4ffe80...) has 202 DXBC shaders as RCDATA,
  including all 48 lsfg-vk loads (IDs 255-302). Neither the DLL nor anything
  from it goes in the repo or a release.
- The shaders are turned into SPIR-V with DXVK's DXBC compiler. lsfg-vk's copy
  of it (`PancakeTAS/dxbc`) is gone, so it's taken from DXVK v2.6.2 (zlib):
  `src/dxbc`, `src/spirv` and a few `src/util` headers, with DXVK's logger, its
  device-based options and its shader object replaced (the compiler returns
  the SPIR-V). This builds; running it on the DLL is waiting on the owner's go
  ahead (the sandbox stops running programs built from outside code).
- lsfg-vk's frame generation library makes its own Vulkan device and shares
  images over Linux file descriptors. It's to record into RT64's own command
  lists on RT64's device instead: no second device, nothing Linux-only. Its
  shaders need `vulkanMemoryModel` and its barriers `synchronization2`, which
  RT64's device (Vulkan 1.2) doesn't enable; plume is to enable them where
  supported.
- In RT64's present (`rt64_present_queue.cpp`), with Lossless on: the VI
  output goes to an image of its own, frame generation makes 1-3 frames
  between it and the last one, those are presented spaced over the game
  frame, then the real one; the menu is drawn on each.

## 2026-11-08, round 175: the grenade's bounce with the BattleTanx 1 effects

**Report:** Sound Channels seems fine so far. The grenade's bounce sound is
missing with BattleTanx 1 Sound Effects on, and back with it off.

**Found** (Tank Wars, the game's All Weapons code, enemies off; A fires the
special weapon, B picks the next one): the grenade plays ga47 (launch), ga22
twice (the bounces), then ga10 (explosion). ga22 was replaced by the first
game's sound 26 (round 159, 23 semitones). The two are the same sound (their
loudness over time matches), but the resampler's ratio (voice +0x44, read in
`n_alResamplePull` before its clamp at `0x801011C0`) was:
- off: 1.4142 (ga22, half an octave up for the bounce);
- on: 2.0, the mixer's limit. The 44.1 kHz sample would need 1.414 x 3.775
  = 5.3, so it played about 17 semitones low and 2.7 times long.

In a fight with enemies on and every weapon fired, 14 different replaced
effects played and none reached 2.0. The bounce is the only one found
played that high.

**Fix** (`src/main/bt1_sounds.cpp`): ga22 is no longer replaced; the
grenade keeps this game's bounce. Nothing else was seen using ga22.

## 2026-11-08, round 174: Sound Channels

**Report:** round 173 fixed the Rattler's cannon; the M1A1 is good too.

**Request** (a player, via the owner): more sound channels. "Whenever
there's a lot of chaos going on; sounds will just refuse to play."

**Cause.** The game starts libmus (MusInitialize, `func_800FAFBC`) once at
boot from `func_80097560`, with a musConfig at sp+0x10: 42 channels, a
0x3EBC0-byte heap at `0x801B45D8`, 0x100 synth updates, 0x1000 RSP commands,
58 DMA buffers of 0x800. The synth gets one voice per channel
(`func_800FF560`). Music and effects share them. `__MusIntStartEffect`
(`func_800FD8B8`) takes a free channel, or else the playing one with the
lowest priority if it's below the new effect's, or else drops the effect.
In Tank Wars, driving and firing, all 42 were busy the whole time.

**Feature** (`src/game/sound_channels.cpp`, Sound tab, takes effect at the
next start): Original (42), 64, 96, 128 or 256. Before the MusInitialize
call (hook at `0x80097608`), the count goes up; updates, RSP commands and
DMA buffers grow in proportion; the heap moves to unused memory above 8 MB
(`0x80800000`, 2 MB; the audio microcode reads anywhere in the first
16 MB). The old heap had 27 KB free, too little to grow in place.

**Checked in the sandbox** (Tank Wars, driving and firing):
- Busy channels at most: 42 of 42 at Original, 108 of 128, 124 of 256.
- libmus heap used: 0x38220 at Original, 0x97C00 at 128, 0x125FF0 at 256.
- The audio output at 256 has the same level as at Original (no silence
  or garbage). Not listened to.

**Android:** the heap is above 8 MB, like the draw-limit buffers (round
161), so it needs the same check there.

**Grenade bounce:** see round 175.

## 2026-11-08, round 173: the Rattler's cannon is its own part, drawn two ways

**Report** (round 172's test switch, `BTGA_TURRET_TEST` 1 to 4):
- `1` (turret rotation not interpolated): the Rattler is good in turns but
  still jumps over hills; the M1A1's turret jitters badly in turns.
- `2` (turret not interpolated): the same for the Rattler; the M1A1's turret
  jitters moving forward and turning.
- `3` (turret has no ID): the same for the Rattler; the M1A1's turret gets
  its occasional jitter from before.
- `4` (turret and hull not interpolated): both tanks jitter badly.

So the jumping part isn't the turret: with the turret not interpolated at
all, the Rattler's cannon still jumped.

**Cause.** The cannon is another extra part, built in the scratch matrix
`0x8021B478` (the barrels spin about 30 degrees a frame while firing). It
had no tank ID, so it was named by the shared scratch address, and the ID
passed from tank to tank, as round 169 found for `0x8021B500` and
`0x8021B548`. It's drawn two ways:
- by `func_800AE184`, like the hull and turret (one tank at a time in
  mission 1);
- by `func_80092C38` at `0x80094590`, through the generic model drawer
  `func_800AD9A8` (frame `0x88`). That frame holds the part's matrix (the
  caller's `$s0`, at `0x58`) and the tank (`$s3`, at `0x64`). Its stack
  arguments mark the call: `0x18` is the caller's sp + `0x1E8`, and `0x1C`
  is 1.

**Fix** (`src/game/interpolation_ids.cpp`): `0x8021B478` is an extra part,
with IDs tank + 11 + 8 * k, and both drawers name the tank. In the sandbox
(mission 1 as the Rattler, turning and firing), 1,500 of 1,500 cannon
matrices got tank IDs (about 80% before). The largest change between frames
was the barrels' 30-degree spin, which interpolates, so round 171's snap
didn't fire.

**Removed** round 172's test switch (`BTGA_TURRET_TEST`); turrets are back
as in round 171.

**Not done:** about 10% of hull and 6% of turret matrices still have no tank
ID in play. Most come through the same `func_800AD9A8` call, built in the
hull or turret scratch for another part of the model (`$s0` isn't the
scratch). Some come from another caller. That may be the M1A1's occasional
turret jitter. It wasn't changed here, so the cannon can be tested on its own.

## 2026-11-08, round 172: Rattler cannon still swinging; a test switch

**Report** (video, round 171's build): still happening.

**Video:** in a bounce over a bump (frames 122-125 at 60 fps), the cannon
rises above the hull, shifted right and tilted. It's worst on 122 and 124,
but off on 123 and 125 too. So it isn't only round 171's half-turn flip.

**Checked in the sandbox** (mission 1 as the Rattler; nothing wrong found):
- Every tank-part matrix load in the walker was tagged with its own ID
  (62,000 loads, none untagged).
- Hull and turret matrices are rigid (scale 1, orthogonal) and share their
  position. Their up vectors agree to 0.99.
- No display list drawn under a tank ID has a `G_MTX` or `G_POPMTX` inside,
  so the cannon has no nested matrix.
- The only builds without a tank object come from `func_800947C4`, the
  Change Tank screen's ghost tank.
- The sandbox can't show in-between frames reliably, so the swing itself
  hasn't been seen here.

**Test switch** (TEMPORARY, `src/game/interpolation_ids.cpp`):
`BTGA_TURRET_TEST` in the environment changes how tank turrets (IDs tank +
3, recorded as they're queued) are interpolated, to narrow it down on the
owner's PC:
- `1`: rotation not interpolated.
- `2`: not interpolated at all.
- `3`: no ID (automatic matching).
- `4`: as 2, and hulls too.

Remove it once it has done its job.

## 2026-11-08, round 171: the Rattler's cannon swinging off on in-between frames

**Report** (video, 0.1.8, above the original frame rate): the Rattler's
cannon still jitters, especially in turns.

**Video:**
- On two in-between frames in a row (347 and 349 at 60 fps), the cannon is
  thrown left and tilted.
- The game's own frames around them (346, 348, 350) look right.
- Round 169's extra-part IDs are not involved: the Rattler's cannon is its
  turret (`0x8021B2E8`, ID tank + 3), and the Rattler has no extra parts.

**Findings** (sandbox, mission 1 as the Rattler, picked on the Change Tank
screen with All Tanks All Levels; logged every part the tank drawer builds):
- Each tank part is built once a frame with its own ID, and no ID jumps
  between tanks.
- The turret's matrix carries its own world-space aim at the hull's
  position, not the hull's rotation times a local one.
- No turret turned more than 60 degrees in a frame in that run. The jump
  wasn't reproduced, and the sandbox can't show in-between frames reliably.

**Reasoning:** the same swing on two in-between frames in a row, with the
real frames correct, fits a turret turning about half a turn and back. The
round, many-barrelled cannon looks the same at both angles on the game's
frames, and RT64 blends through the angle between.

**Change** (`src/game/interpolation_ids.cpp`): every tank part (odd ID) has
its rotation compared with the last frame's. If it turned more than 45
degrees, its matrix group skips rotation for that frame. Position and scale
are still interpolated, so it takes its new angle as it is, as round 156's
sprites do. In the sandbox that happened 18 times in 10,000 checks, all at
the level start (tanks placed), none in ordinary turns. Needs the owner's
check in a Rattler.

## 2026-11-08, round 170: 0.1.8

Version 0.1.8 (`version_string` in `src/main/main.cpp`). It's PC only; the
Android branch gets it later.

**Release scan:** no testing switches or debug prints left from rounds
168-169, no ROM or ROM-derived files tracked, and no lib patch changes
since 0.1.7.

**New since 0.1.7**, confirmed by the owner:
- BattleTanx 1 Sound Effects replaces 34 effects instead of 22 (round 168).
  The 12 new pairs come from a contributor's matches. Each replaced effect
  now has its own pitch shift, and ga36 uses a different BattleTanx 1 sound.
- The Rattler's cannon no longer floats off its hull at higher frame rates.
  The same goes for other tanks' extra parts (round 169).

## 2026-11-08, round 169: the Rattler's cannon floating off its hull

**Report** (a video from the owner, above the original frame rate): the
Rattler's cannon sometimes jumps while moving.

**Video:** for about two game frames the cannon floats above the hull,
tilted, then drops back into place.

**Cause:**
- `func_800AE184` draws a tank's parts from shared scratch matrices. Round
  136 named the hull (`0x8021B2A0`) and turret (`0x8021B2E8`) by the tank
  object (`object | 1`, `object | 3`).
- Some tanks also draw extra parts from two more scratch matrices,
  `0x8021B500` and `0x8021B548`. Each is several meshes under one Mtx, and
  some are built twice in a frame. The Rattler's cannon is among them.
- Those parts kept the scratch address as their ID. Whenever two such tanks
  were drawn, it fell back to automatic matching. When only one was, that
  tank's part had the ID.
- So the ID moved from tank to tank between frames, and RT64 blended one
  tank's cannon toward another's.
- Logged in Tank Wars: 4 of the 10 tank objects drew these parts.

**Fix** (`src/game/interpolation_ids.cpp`): the extra parts are named by the
tank as well: `object + 5` (`0x8021B500`) or `object + 7` (`0x8021B548`),
`+ 8 * k` for the k-th one that tank builds from it that frame. These are
odd like the other tank IDs, below the next tank (0x4CC on). The same checks
as the hull and turret apply (the drawer's own argument at `0x4C` of its
frame).

**Sandbox:** over a Tank Wars run, the extra parts were queued 4,519 times,
all with per-tank IDs, and no ID was shared by two Mtx in a frame. The
blending itself can't be seen here (no rendering above the game's rate).

## 2026-11-08, round 168: more BattleTanx 1 sound effects (contributor's matches)

**Request:** a contributor matched sounds from N64SoundListTool rips. The
owner listened through a pack of his 21 pairs and confirmed all of them.

**Names:** his rips call this game's effects `BANK_00_INSTR_<n>_SND_0000` and
the first game's `BANK_00_INSTR_0000_SND_<n>`, both in hex. That's this
game's table order (76 entries at ROM `0x58FAE0`, none skipped or repeated)
and the first game's sound order in its effects bank (`0x215620`; its music
bank is at `0x298D60`). 8 of his pairs were exactly ours.

**Finding:** our matches are all this game's sample slowed 23 semitones
(3.77 times the samples). Six of his pairs are a steady 2.82, 18 semitones,
which is why the first pack (built for 23) made them sound "close but not
quite". The owner listened to each at both speeds and picked the
length-matched one for all but ga32.

**Change** (`src/main/bt1_sounds.cpp`): each replacement carries its own
shift, the length ratio in whole semitones (or 23 for ga32). From 22 to 34
replaced effects:
- New: ga02 (28 semitones), ga03 (11), ga04 (18), ga09 (20), ga14 (13),
  ga15 (18, loops like its partner), ga17 (18), ga20 (18), ga25 (19),
  ga27 (18), ga31 (19), ga32 (23).
- Changed: ga36 is now bt15 (19) instead of bt23 (bt23 goes to ga14);
  ga35 is now 25 semitones instead of 23, the owner's length-matched pick.
- The detune floats (+0x28) were tried for fractional shifts and dropped:
  libmus adds them to the note, but 1.0, 4.0 and 12.0 all gave the same
  3.8% rise. The fractional ratios (2.91, 3.09, 3.23) are most likely
  trimmed samples rather than odd shifts.

**Sandbox** (Tank Wars, playback ratios at `n_alResamplePull`): ga02 0.236
to 1.19, ga03 0.315 to 0.595, ga20 0.315 to 0.89, ga35 0.375 to 1.59, ga36
0.315 to 0.94. The highest is 1.59, under the mixer's 2.0. Needs the owner's
ears in game.

ga25 and ga31 fell between two whole semitones (18.5 and 19.5). The owner
compared each at both pitches against the original and picked 19 for both.

## 2026-11-07, round 167: 0.1.7

Version 0.1.7 (`version_string` in `src/main/main.cpp`), PC only; the
Android branch gets it later.

**Release scan:**
- No testing switches or debug prints left from rounds 158-166.
- No ROM or ROM-derived files tracked. The first game's sound effects stay
  in the user's app folder.
- No build-machine or personal paths.
- Lib patches since 0.1.6: RecompFrontend 0014 (option buttons, round 159)
  and 0015 (mouse bindings and capture, rounds 163-164).

**New since 0.1.6**, confirmed by the owner except where noted:

- Graphics tab:
  - **Fog** On / Off (round 158).
  - **Draw Distance** Original / Far / Very Far / Map Edge (rounds 158,
    160-161). Campaign camera sequences no longer reset it, and the farther
    settings get room in the per-frame draw buffers. Very Far and Map Edge
    were confirmed by the owner, with no blinking.
- Sound tab:
  - **BattleTanx 1 Sound Effects**, with a Load BattleTanx ROM button
    (round 159).
  - **Sound Effects Reverb** and its amount (round 162).
- Mouse:
  - Mouse buttons (side buttons too) and the scroll wheel can be bound on
    the Controls tab, with left click on the main gun and right click on R
    by default (rounds 163-164).
  - **Mouse Stick** on the General tab (Off / Turn / Full, with
    sensitivity), steady in hard turns (round 164).
- Explosion fire and smoke no longer flash on in-between frames (round 165).
- Radar arrows follow their tanks through camera turns instead of trailing
  a frame behind (round 166). The owner calls it good enough: in a fast
  waggle the arrows, smoothed as screen positions, still drift slightly
  from the tanks, which are smoothed in 3D.
- The "Maximum Visibility" GameShark code is removed from the Hacks tab.
  It patched RSP microcode that RT64 doesn't run (round 158).

**Not checked yet:**
- 2-player split screen with the new options and the arrows.
- All Tanks All Levels through the late missions (round 150).

## 2026-11-07, round 166: radar arrows a frame behind the camera

**Report:** the arrows are smooth, but when the camera waggles they lag and
then settle into place.

**Cause:**

- `func_800C8B74`, during the frame's update (from `func_80091768` at
  `0x80092468`, for a tank with radar, flag `0x200` at +0x1E0), fills the
  arrow table at `0x803A5990` (+ view * 0x100 + slot * 8: x - 4, y - 7,
  flags). It goes through `func_800C877C`, which projects each tank with
  `func_800ACCB4(position, out, a2, view)`.
- That runs before the frame's camera moves, so in a turn each arrow sat
  where its tank had been on screen a frame earlier.
- Sandbox (Tank Wars, radar flag forced on for the test, steady turn): the
  arrows sat about 70 pixels beside their tanks.
- At 30 fps this was a small offset during turns. Interpolated, the arrows
  visibly trailed their tanks and caught up once the camera stopped.

**Fix** (`src/game/marker_interp.cpp`, hooks in `func_800C877C` before
`0x800C89F0` and `0x800C8A40`):

- Each projection's inputs (the position copied, the view) are kept with the
  table entry they wrote.
- When the arrow widget starts (the frame is being drawn, every view's
  camera final), each is projected again with `func_800ACCB4`, which only
  reads that view's matrices. The entry gets the new position.
- An entry that no longer holds what was written for it, or no longer
  projects, is left as it was.

**Sandbox:** standing still, re-projection moves the arrows by about 0-1
units (out of the game's 320-unit width). In a turn it moves them 13-58
units back onto their tanks, and screenshots mid-turn show each arrow over
its tank.

## 2026-11-07, round 165: explosion flashes from mismatched sprite pairs

**Report** (a video from the owner, 60 fps, Refresh Rate above 30):
explosions still flash between their sprites.

**Video:** frame by frame, the big fireballs are continuous. Small burning
bits on a wreck show on one displayed frame and are gone on the next, at the
display rate. So it's the in-between frames, not the game's own.

**Findings** (temporary probe on round 155's sprite pairing, Tank Wars):

- No sprite has a negative size (no mirroring).
- Sprites are never paired across kinds: the second queue's group key
  (entry +0 in `$s4`, the material func_8007B498 groups by) never differs
  within a pair.
- But about 2% of pairs change size more than 2.5 times between frames, and
  4% more than 2 times. A growing fireball changes 1.2-1.7 times a frame.
- Those are puffs dying and new, small ones starting where they were. The
  pairing joined them, and RT64 showed a puff swelling or shrinking through
  the in-between frames.

**Fix** (`src/game/interpolation_ids.cpp`): a sprite pairs only with a
previous one within 2 times its width and height (`kSpriteSizeRatio`). The
rest get a new ID and snap. Needs a check on a PC at a high refresh rate,
since the sandbox can't render above the game's rate.

## 2026-11-07, round 164: steadier Mouse Stick; default mouse binds

**Report:** mouse support works well, but the tank wobbles when turning
hard with Mouse Stick on Turn. With a controller or the keyboard it's
smooth.

**Cause:** the stick was the motion since the game's last controller read.
Motion reaches the game in bursts, once per pass of the window's event
loop, and those passes don't line up with the game's reads. In a hard turn
the stick alternated read by read between full and partial or empty.

**Fix:**
- The frontend keeps a running total of the mouse's motion
  (`get_mouse_motion_total` in `lib-patches/RecompFrontend/0015`, replacing
  `get_mouse_deltas_raw`).
- Mouse Stick turns the change over the last 80 ms into a speed: 750 pixels
  a second is full deflection at 100%, as before.
- A hard turn now stays at full stick from read to read.
- The sandbox renders too slowly to judge the smoothness (its events arrive
  every few frames), so it needs a check on a PC.

**Default mouse binds** (request): the keyboard defaults gain the left
mouse button on Z (main gun) and the right one on R (secondary), set in
`src/main/main.cpp` with `set_default_mapping_for_keyboard`. Saved bindings
are kept, so they apply to a new setup or Reset to Defaults. Sandbox: left
clicks fired the main gun (ammo 100 to 96). R couldn't be checked there,
because no special weapon had been picked up.

## 2026-11-07, round 163: mouse support (bindable buttons, Mouse Stick)

**Request:** basic mouse support. It doesn't need direct aiming like
snprecomp's, but it should be bindable, probably with the mouse as the
stick, and the side buttons should be bindable too.

**Bindings** (`lib-patches/RecompFrontend/0015-mouse-bindings-and-capture.patch`):

- snprecomp's 0008 (mouse buttons bound like keys on the Controls tab:
  left, middle, right and the side buttons X1/X2).
- snprecomp's 0001 (a game callback that captures the mouse while the game
  runs with no menu open).
- Two additions:
  - The scroll wheel's notches can be bound too (inputs 30 and 31, up and
    down), each a press for one controller read. The game polls
    (`poll_inputs`) once per controller read, so a notch is never missed.
  - `get_mouse_deltas_raw`, the motion without the unrelated
    mouse-sensitivity option.

**Mouse Stick** (General tab, `src/main/mouse_stick.cpp`): Off (default) /
Turn / Full, with a sensitivity slider (5-300%).

- Turn adds the mouse's left-right motion since the last controller read to
  player 1's stick X. At 100%, 25 pixels is full deflection.
- Full also drives with up-down motion (up is forward).
- While it's on, the mouse is captured in the window during play. Opening
  the menu frees it.
- It's the input callback (`btga::get_n64_input_with_mouse`) wrapping
  recompinput's `get_n64_input`.

**Sandbox:** with Turn on in Tank Wars, 15-pixel moves gave stick X 0.60.
The button and wheel bindings weren't clicked through here (no way to
drive the Controls tab's binding prompt), so they need a check on a PC.
Default bindings are unchanged.

## 2026-11-07, round 162: Sound Effects Reverb option

**Request:** reverb like the Turok Rage Wars port's Weapon Reverb, kept
slight.

**Findings** (temporary probes):

- The synth is set up by `func_800FE778`, this game's own copy of
  `n_alSynNew`. The `n_alSynNew` at `0x80102350` is never called. Its config
  has fxType 6, a custom room at `0x801266B8` (4 sections, length 4000).
- Each voice's FX mix (0-127) arrives as a parameter update, which
  `n_alEnvmixerPull` turns into dry and wet amounts at `0x801003C0`. The
  voice-start path at `0x801001A8` is never used.
- In Tank Wars, the music's voices (samples past the music bank at ROM
  `0x61A698`) send 20-50. The effects (samples from `0x593A28`) mostly
  send 0, with a few at 10-50.

**Option** (`src/game/sfx_reverb.cpp`, `src/main/game_config.cpp`): Sound
Effects Reverb (off by default) and an amount slider (default 30%). It works
as Turok's Weapon Reverb: the slider adds up to 30% of 127 to a voice's FX
mix, here for every sound-effect voice. A voice counts as a sound effect if
its wave table's base is in the effects' sample data, or past the end of the
8 MB ROM (the first game's effects, round 159). The music is left as it is.

Sandbox: with the option on at 30%, the effects' mix updates go from 0 to
11. Needs the owner's ears.

## 2026-11-07, round 161: Very Far and Map Edge draw distances

**Request:** a draw distance beyond Far, or out to the edge of the map.

**Options:** Draw Distance is now Original / Far (x3) / Very Far (x6) /
Map Edge (`src/game/view_distance.cpp`). Map Edge sets every store of the
draw distance to 45,000, and the others are capped there. The ceiling: the
scenery cull (`func_800AF978`, passing the square on to `func_800AB980`) and
`func_800E2F9C` / `func_800E3460` (the square times 0.92) square the
distance in a 32-bit int, which overflows past 46,340. Nothing else limits
it: the far plane goes to `guPerspective` (`0x80109090`) as a float, and
the scenery region list (`func_800ABE6C`, 256 slots on the stack) held at
most 5 regions.

**Limits it ran into** (temporary probes, mission 1's start at Map Edge):

- The display-list buffer. The queue writers stopped at `base + 0xADE0`
  with 24 bytes to spare and dropped the rest of the queue (round 120's
  limit).
- Mesh-draw items reached 1,745 of 2,288 (dropped once full).
- Mesh entries (92 of 300) and the matrix buffer (0x1280 of 0xC000) were
  fine.

**Fix** (`src/game/draw_limits.cpp`):

- Both display-list buffers move to unused memory at `0x80C40000`,
  `0x40000` bytes each. This is round 120's relocation, reverted in round
  121 because that flicker turned out to be RT64's.
- With the draw distance above Original, latched once a frame at the pool
  reset (`func_8007B03C`):
  - the cut-off becomes `0x30000` (hooks before `0x8007B6E8` and
    `0x8007B984`);
  - the item pool moves to `0x80C00000` with room for `0x2000` items
    (hooks before `0x8007B258` and `0x8007B3A8`).
- At Original the game keeps its own limits.

**Sandbox:**

- Map Edge, mission 1: no draws dropped, about 150 KB of buffer to spare,
  items peaked at 1,680.
- Original: the same headroom as before (about 32 KB), no drops.
- Tank Wars at Map Edge shows the whole arena.
- The governor still trims the distance by 50 a second under 20 fps (the
  sandbox's software renderer is that slow).

## 2026-11-07, round 160: Far draw distance survives campaign camera scripts

**Report:** with Draw Distance on Far, things still visibly draw in.

**Findings** (temporary hooks, since removed):

- In Tank Wars, Far works. The farthest object the visibility test
  (`func_800AA664`, distance against the draw distance plus the object's
  radius) let through was about 7,525 units, against 4,396 on Original.
- Campaign camera scripts (`func_800D25E0`) also write the draw distance
  at 0x8023A060. A shot stores its own value (0x800D289C), and the end of
  the script stores 5000 (0x800D28B0). So once a mission's opening camera
  sequence ran, Far was back to the original 5000 for the rest of the
  mission. Tank Wars and mission 1 have no such script, which is why
  round 158's checks didn't catch it.

**Fix:** the same hook as the scene start (`btga_scene_draw_distance`, x3
when Far is on) now also runs before both camera-script stores
(`battletanxga.us.rev0.toml`). Nothing changes with Original.

**Limits:** scenery culling squares the distance in a 32-bit int, so it
must stay under about 46,000 (on Far, the scripts' 5000 becomes 15,000). The
governor still lowers the distance by 50 a second while the game runs
under 20 fps.

Needs a check in a mission that opens with a camera sequence.

## 2026-11-07, round 159: BattleTanx 1 Sound Effects option

**Request** (issue #3): the first game's sound effects, which sound better.

**Findings** (the owner's BattleTanx (USA) ROM, in the sandbox only):

- This game's effects are libmus's `ptr_bank_t` ("N64 PtrTablesV2") at ROM
  0x58FAE0 (76 samples; music's is at 0x61A698), DMA'd as is at boot, with
  sample data from 0x593A28 (found from the 0x800-byte sample DMAs). The
  first game uses libultra's sound player instead: an `ALBankFile` at
  0x215620 (49 sounds, one instrument) with sample data at 0x100000.
- Both are VADPCM with order-2, 4-predictor books. Decoded and compared
  (envelopes, then spectrograms over 150 Hz-5.2 kHz), many of this game's
  effects are the first game's resampled down by exactly 2^(23/12) = 3.775:
  44.1 kHz to about 11.7 kHz.
- The owner listened through a pack (each effect beside its three best
  candidates) and confirmed 22 pairs; the rest stay as they are.
- Measured at the mixer (`n_alResamplePull`, temporary): the effects play
  at ratios 0.236-0.53 of the 22,050 Hz output (plus 1.0 for the first few
  pulls of a voice, before libmus sets its pitch).

**Feature** (`src/main/bt1_sounds.cpp`, as snprecomp's Spanish voices):
**BattleTanx 1 Sound Effects** on the Sound tab with a **Load BattleTanx
ROM** button (`lib-patches/RecompFrontend/0014-option-buttons.patch`,
snprecomp's 0006 rebased onto our 0011-0013). The button checks the ROM
(fingerprints of the bank and sample data) and keeps both in
`battletanx1_sounds.bin` in the app folder. At game start (the game
entry's `on_init_callback`), with the option on, the sample data is added
past the end of the ROM and, for each confirmed pair, the effects table's
wave table gets the first game's base, length, book and (for the two that
loop) loop with its state, and the base-note byte goes **up** 23: libmus
plays a sample faster the higher it is (the first try, -23, made the
ratios 3.7 times lower). No game code changes.

Sandbox: the replaced effects now play at 1.19-1.41 (3.775 times their old
ratios, under the mixer's 2.0 limit), the others are unchanged; a match's
recorded mix has twice the energy above 6 kHz. By sample loudness most
pairs are within 1.5 dB; ga26, ga28, ga00 and ga34 are 3-6 dB quieter in
the first game's version. Needs the owner's ears in game.

## 2026-11-07, round 158: Fog and Draw Distance options

**Request** (issue #3): a way to turn the fog off.

Two options at the end of the Graphics tab, both defaulting to the game's
own behaviour (`src/game/view_distance.cpp`, `src/main/game_config.cpp`):

- **Fog** On / Off. `func_8007A250` sets the fog once a frame with the
  game's only `G_MOVEWORD G_MW_FOG`, 0x64009D00 = `gSPFogPosition(995,
  1000)`. Off replaces the word with 0 (multiplier and offset 0) at
  0x8007A688, so no vertex gets any fog.
- **Draw Distance** Original / Far. The int at 0x8023A060 is the draw
  distance and sets the far plane (and so where the fog sits; round 110).
  `func_8009AE38` resets it at each scene start (3400 / 2866 / 1800 by
  layout) and the governor `func_80099FE8` adds 50 a second up to 5000.
  Far triples the scene-start value at 0x8009AF4C; the governor leaves
  values over 5000 alone (it only lowers them under 20 fps).

With the fog off and the original distance, things at the edge pop in
instead of fading; the option's text suggests pairing it with Far.

Also: the Hacks tab's "Maximum Visibility" GameShark code is removed. It
writes 0x800F9522, inside the RSP graphics microcode (the words there are
vector instructions), which RT64 doesn't run, so it never did anything.

Sandbox (mission 1's opening view, all four combinations): fog off clears
the haze on the distant hangars and tower; Far moves the fog out (draw
distance 10200). The main queue stays at about 470 of its 2288 records and
the display list keeps over 32 KB free, as with the original distance.

## 2026-11-05, round 157: 0.1.6

Version 0.1.6 (`version_string` in `src/main/main.cpp`). Release scan: no
testing switches or debug prints left from rounds 152-156 (`BTGA_PACING_LOG`
stays as a documented switch), no ROM or ROM-derived files tracked, no
build-machine or personal paths; lib patches unchanged since 0.1.4
(RecompFrontend 0011-0013, plume 0003-0004, RT64 0001, 0009, 0011-0015,
0018, 0019, 0021).

New since 0.1.5, confirmed by the owner except where noted:

- Radar arrows stay over their tanks at 16:9 (round 152), including past
  the 4:3 edge (round 154).
- Radar arrows interpolated above 30 fps (round 153), at the screen edges
  and in fast turns too (round 154).
- Effect sprites (fire, smoke) keep interpolation IDs (round 155) and
  flying wreckage and other objects drawn from stack matrices too (round
  156): debris much smoother; fire and smoke smoother, though their
  animation frames still change at the game's rate.
- The heap keeps its last 128 KB for the arrows' display lists (round 153;
  still nearly 4 MB).

Not checked yet: 2-player split screen with the arrows and the new IDs;
All Tanks All Levels through the White House and Brandenburg Gate missions
(round 150).

## 2026-11-05, round 156: flying wreckage and other objects keep their IDs

**Report (user, round 155):** explosions not really fixed, and the flying
wreckage jitters more.

Found by hiding one draw path at a time in the sandbox (temporary):

- The wreckage isn't a sprite. Each piece is an object drawn by
  `func_800DA340` (from the object loop, below), which builds its matrix
  in its own stack frame (sp+0x20) and draws through `func_800AE7F0`,
  `func_800AE4D0` or `func_800AE710`. Every piece names the same scratch
  matrix, so they were on automatic matching; before round 155 their
  groups were mostly over round 147's limit and stepped at the game's
  rate, and with the sprites out of the automatic pool they were matched,
  often with the wrong piece: more jitter. Dozens of other object types
  draw the same way, `func_800AE4D0` with a stack matrix.
- Round 155 also stopped interpolating the sprites' angle (the first
  game's fireballs get a new one every frame), and spinning flat pieces
  then turned at 30 fps.

**Fix** (`src/game/interpolation_ids.cpp`):

- `func_800A1FDC` draws every object through its type's draw function
  (table at 0x80224B60, records 0x44 bytes from 0x80224EF0). Hooks around
  that call (0x800A20F8, 0x800A2100) note the object being drawn. A
  matrix queued from a float matrix in the caller's stack while an object
  is drawn gets an ID from the object's record and the part's order in
  that draw, but only for an object that drew the same number of parts in
  the two frames before, as the first game's port does for its debris.
  Tanks keep round 145's IDs.
- Sprites: the angle is interpolated again when it changed by less than
  45 degrees since the last frame.

Sandbox (Tank Wars, explosions): 80-95% of the parts drawn from stack
matrices get an object ID; the picture is unchanged at the game's rate.
Smoothness above 30 fps still needs checking on a real PC.

## 2026-11-05, round 155: effect sprites keep their IDs (explosions)

**Report (user):** above Original framerate, explosion sprites still
flicker or move at a lower rate than the rest. The first game's port
doesn't show it: its rounds 8 and 11 gave its effect sprites IDs.

- This game queues effect sprites separately from models:
  `func_8007B498` (called from `func_800AD14C` and `func_800AD6A8`) records
  each sprite's world position (+0xC/+0x10/+0x14), angle (+0xA) and size
  (+0x18/+0x1C) in 0x28-byte records from 0x80177AE0, in 32 buckets per
  view from 0x8017CE60. A second walker, `func_8007B8EC` (from
  `func_8009B0F0`), builds a camera-facing matrix for each record in each
  view, converts it into the per-frame Mtx pool and loads it through
  `func_8007AC34` at 0x8007BC3C. None of the round 145 hooks were in it,
  so every sprite was on RT64's automatic matching: look-alike sprites
  paired with each other (flicker on in-between frames), and round 147's
  group limit skips the biggest groups of them (the lower rate).

**Fix** (`src/game/interpolation_ids.cpp`, hooks at 0x8007BA50, 0x8007BC3C
and 0x8007BCB8): before each sprite's matrix load, a matrix group whose ID
comes from pairing the sprite with the previous frame's sprite in the same
view nearest to where that one was heading (its position plus its last
movement), within 64 units, or 128 for a sprite seen only once, as the
first game does. Position and size are interpolated, the angle isn't.
Each view's own matrix load goes back to automatic matching, and the
group is popped at the walker's exit. Same display-list limit check as the
main walker (0xEC($sp) here).

Checked in the sandbox (Tank Wars, explosions): about 93-95% of sprites
keep their ID from frame to frame, the rest are new, and explosions look
the same at the game's rate. Smoothness still needs checking above 30 fps
on a real PC.

## 2026-11-05, round 154: radar arrows at the screen edges and in fast turns

**Report (user, round 153):** the arrows are smooth in normal movement but
still stutter when the camera turns to the far left or right.

- `func_8007C364` clamps a rectangle's negative coordinates to 0 (and
  moves its texture coordinates to match). An arrow over a tank left of
  the 4:3 area came out cut off or, entirely left of it, zero wide, and
  round 153 stopped converting at the first zero-wide one, so every arrow
  after it stayed a rectangle at 30 fps. Those arrows were never visible
  either (before round 152 too).
- Pairing allowed 24 pixels between frames; a fast turn moves the arrows
  further, so they got new IDs every frame and weren't interpolated.

**Fix** (`src/game/marker_interp.cpp`): the texture-rectangle hook also
records, while the arrow widget runs, each `func_8007C364` call's display
list position and real rectangle (x, y and (u1 - u0) * scale by
(v1 - v0) * scale from its arguments). Each rectangle is converted with
its call's rectangle, with the texture coordinates moved back to the real
corner, and one that can't be converted is skipped instead of ending the
pass. Pairing now only pairs arrows of the same colour (the prim colour
before each rectangle) and measures from where the previous arrow's last
movement would put it, within 32 pixels.

Checked in the sandbox (Tank Wars, radar flag forced on for the test):
every arrow converted (307 of 307 in a run, 23 of them with negative x),
and an arrow over a tank at the far left of the 16:9 view now shows.

## 2026-11-04, round 153: radar arrows interpolated at higher refresh rates

**Report (user, round 152's build):** the arrows now sit on their tanks,
but above 30 fps they jitter: they step at the game's rate while the tanks
move smoothly.

- RT64 interpolates perspective and orthographic draws by pairing their
  matrices between frames (`GameFrame::set` only builds scenes from those
  two projection types); rectangles are never interpolated. The arrows
  are texture rectangles.

**Fix** (`src/game/marker_interp.cpp`, new): when `func_800C8484`'s HUD
element is done, each arrow rectangle in what it wrote (`G_TEXRECT`,
`G_RDPHALF_1`, `G_RDPHALF_2`) becomes `gSPDisplayList` and two no-ops. The
called list draws the same texels as two triangles: full-screen viewport,
an orthographic projection (pushed and popped with RT64's extended
commands, as are geometry mode and other mode), and a modelview matrix
that moves the quad into place inside `gEXMatrixGroup` with position
interpolation. Each arrow keeps its ID by pairing with the nearest arrow
(within 24 pixels) of the same widget call in the previous frame.

- The texture load, colour and combiner the game set for the rectangle
  stay in place; the list only adds what triangles need.
- Found along the way: the HUD draws with `G_TP_NONE`, and RT64 halves
  triangle (not rectangle) texture coordinates in that mode, so the list
  sets `G_TP_PERSP`. A rectangle samples pixel i at s + i * dsdx and a
  triangle at the pixel centre, so the quad's coordinates start half a
  step earlier. It also uses point filtering: the rectangles always landed
  on texel centres, so the HUD's bilinear filter never showed, but at the
  in-between positions it blurred the pixel art.
- The lists, matrices and vertices go in the last 128 KB of RDRAM
  (0x807E0000), now kept out of round 150's heap (still nearly 4 MB), in
  eight rotating 16 KB slots, one per widget call.

Checked in the sandbox (Tank Wars, radar flag forced on for the test):
the arrows match the rectangles' shape, colours and positions, including
past the 4:3 edge, and nothing changes without the radar. The sandbox
can't render above the game's frame rate, so the smoothing itself still
needs checking on real hardware.

## 2026-11-04, round 152: radar arrows stay on their tanks in widescreen

**Report (Discord, 0.1.5):** in Expand with HUD Placement 16:9, the radar
markers (the arrows over the other tanks) sit to the left of the tanks.

- The arrows come with the radar pickup (the tank's flag 0x200 at +0x1E0)
  and only show outside the campaign modes. `func_800C8B74` (called from
  `func_80091768`) runs `func_800C877C` for each tank, which projects it to
  the screen through the same cull record round 98 widened
  (`func_800ACCB4`) and stores x - 4, y - 7 at 0x803A5990 + player * 0x100,
  8 bytes each (count at 0x8011F210 + player).
- They are drawn by `func_800C8484`, a HUD script widget (op 23) whose
  element sits at x 0, so round 102's anchoring put it on the left with the
  rest of the left HUD: about 210 window pixels off at 16:9 (the 4:3 area's
  left margin plus the 16-pixel TV-safe shift). The map is a different
  call (`func_800C7C10`) and was right.

**Fix** (`src/game/widescreen.cpp`): that widget is never anchored, so the
arrows stay where the 3D view puts them. Its rects still get the widened
scissor (`kAlignWideView`), as the game projects tanks out to about x -40
to 380 in the wider view and RT64 would cut those off at the 4:3 edge.

Checked in the sandbox (Tank Wars, 1 player, radar flag forced on for the
test, 16:9): before, every arrow was about 210 pixels left of its tank;
after, each is over its tank, including one at the right edge past the
4:3 area, and the rest of the HUD is anchored as before. Not checked in
2-player split screen.

## 2026-10-24, round 151: 0.1.5

Version 0.1.5, with round 150's bigger heap (the crash at the end of
missions with All Tanks All Levels on). Nothing else changed since 0.1.4.

## 2026-10-24, round 150: a bigger heap (crash after missions with All Tanks)

**Cause confirmed (player, Discord, 0.1.4):** with All Tanks off, both
missions that crashed finished without problems. The fix itself still
needs a run through those missions with All Tanks on.

**Report (Discord, 0.1.4):** with All Tanks All Levels, infinite ammo and
the Edge at maximum range, the game crashed after finishing the White
House mission, and again after the Brandenburg Gate convoy mission:
access violation in `func_800A0750` writing N64 address 0x00000003, under
`func_8009ED00`, `func_800BA6C0`, `func_8007BCF0`.

- `func_800A0750` is the game's LZSS decompressor, writing to the
  destination buffer it was given; `func_8009ED00` reads from the
  cartridge (PI DMA); `func_8007BCF0` gets the buffer from
  `func_800ACEB4`, a bump allocator (free bytes at 0x8023A064, next address
  at 0x8023A068) that returns 0 when a request doesn't fit. Nothing checks,
  so a full heap became a write through a null pointer.
- The heap is 0x15D5D8 bytes (1.4 MB) from 0x8023A070, set up and cleared
  by `func_800ACE70` (boot) and `func_800AF43C` (each level load). Logged
  in the sandbox: mission 1 leaves 621 KB free; with All Tanks 461 KB.
- All Tanks writes two halfwords per level record (19 records, 0x70 apart
  from 0x80124B90). The first (+0x46) is the player's tank list, which
  grows through the campaign (1, 3, 0x103 ...) and costs no memory. The
  second (+0x4A) is the level's tank-type mask (0x010F, 0x0983, up to
  0x7FFF) and is all of the 160 KB: every level then loads every tank
  type, so bigger levels run out at the next load. The same would happen on
  the N64.

**Fix** (`src/game/heap_relocate.cpp`): the game never uses the upper 4 MB
of its 8 MB (checked: all zero through boot, the intro and a level load;
osMemSize is only kept for the debug-port routines). Right after each
setup (hooks at 0x800ACEA4 and 0x800AF488, after the bzero) the heap is
moved to 0x80400000 with 4 MB. All other code reads the two variables,
including the game's own save-and-restore of them. Mission 1 with All
Tanks then uses about 970 KB of it, leaving 3.2 MB.

First tried and dropped: serving only requests that don't fit from the
upper 4 MB. The game frees by restoring the allocator to a saved mark,
which an overflow area can't see, so it filled up, and a forced test
crashed elsewhere on a null pointer.

Verified here: intro, menus and mission 1 run with All Tanks on, with the
heap in its new place. The missions from the report can't be finished in
the sandbox.

## 2026-10-24, round 149: 0.1.4

Version 0.1.4 (`version_string` in `src/main/main.cpp`; the launcher had
still said 0.1.0). Release scan: no testing switches or debug prints left
from rounds 143-148 (`BTGA_PACING_LOG` stays as a documented switch), no ROM
or ROM-derived files tracked, no build-machine or personal paths; lib
patches are RecompFrontend 0011-0013, plume 0003-0004 and RT64 0001, 0009,
0011-0015, 0018, 0019, 0021. The screen filters' shaders (in RT64 patch
0018) are based on public-domain code: Timothy Lottes' CRT shader and
LCD3x by Gigaherz.

New since 0.1.3: the Cheats tab (rounds 139-141), Screen Filter and Bloom
(round 142), interpolation IDs fixing the tank decals (round 145), and the
limit on RT64's matching work fixing the slowdown in heavy scenes above
Original framerate (round 147).

## 2026-10-24, round 148: round 147 confirmed; testing log removed

**Round 147 confirmed (owner, Windows, the intro three times):** no more
slowdown. The log never shows the game waiting for a workload slot (0 ms
throughout); the worst setup+matching is 15 ms (was 40-47 ms), with up to
30 look-alike groups a second left unmatched in the battle (explosion
sprites, now at the game's own rate) and at most about 4,600 pairs checked.

Cleanup: the testing log patch (`0022-perf-log.patch`) is removed, and so
are the counters it read in `0021`. `BTGA_PACING_LOG` stays.

## 2026-10-24, round 147: limit RT64's matching work in heavy scenes

**Round 146 log (owner, Windows, the intro's battle):** in the lagging
stretch, setup+matching took **40-47 ms** per game frame (0-4 ms the rest
of the time), so RT64 had no time for in-between frames (0 of 115 drawn in
one second) and the game waited up to 25-33 ms at a time, 180-420 ms a
second, for a free workload slot. That's the slowdown. (A later stretch
with presentation waits of 90-160 ms and no game waits was around closing
the window.)

**Cause:** in `GameFrame::matchScene` every draw is paired for checking
with every draw of the same hash (combiner, other mode, geometry mode,
triangle count) in the last frame, so a group of look-alike draws costs
the product of the two counts, then a `std::set` insert, a match score and
a sort for each pair. Since round 145 tanks are matched by ID and skip
this; explosion sprites and debris have no owner and remain. In the
sandbox's attract intro (which loops through the battle) the worst group
reached 17,687 pairs.

**Fix:** `lib-patches/rt64/0021-auto-match-group-limit.patch`: a group of
look-alike draws with more than 4,096 pairs, or one that would take the
scene past 16,384, isn't matched. Its draws are shown where they are, at
the game's own rate, as at Original, instead of holding up every frame.
Sandbox, same intro: 186 groups skipped, worst match 9 ms (10 ms without the
limit; the sandbox's counts are lower than the owner's must have been).
The testing log is now `0022-perf-log.patch` and also reports the worst
pair count and the groups skipped.

## 2026-10-24, round 146: timing log for the slowdown in heavy scenes

**Round 145 confirmed (owner, Windows):** the decal flashing and the
decals coming loose in the intro are fixed.

**Still open:** heavy scenes (explosions) slow down, only above Original
framerate (with resolution, MSAA and the rest turned down it still
happens), and round 145 made no difference. The pacing log showed game
frames of 3-4 VIs (66-92 ms) in those stretches, so the game is waiting
on something.

How RT64 can hold the game up: its workload thread renders a game frame
and then the in-between frames up to the next one, and the game's
graphics thread, when it submits its next frame and RT64's ring of
workloads is full, spins in `WorkloadQueue::advanceToNextWorkload` until
the workload thread frees a slot. RT64 already cuts in-between frames
when it runs late (per-frame time budget, and stops when a new workload
is waiting), so something in a heavy frame takes longer than that budget
allows for.

Ruled out here: transform matching. A timer around `GameFrame::match`
(temporary, removed) showed at most 3.6 ms and ~800 candidate pairs while
firing and blowing up a truck at 120 fps in the sandbox.

**Test build:** `lib-patches/rt64/0020-perf-log.patch` (temporary):
`BTGA_RT64_PERF_LOG=1` prints once a second the worst game frame's setup
and matching time, first draw, all draws, time waiting for presentation,
in-between frames drawn of those planned, and how long the game waited
for a free slot. The sandbox can't judge it (software Vulkan: every
frame is cut short); the owner's log during an explosion decides.

## 2026-10-24, round 145: interpolation IDs from the Android branch, now on PC

**Round 144 results (owner, Windows):** at Framerate Original everything is
fine, so it's RT64's interpolation. None of the switches fixed it:
`NO_MATCH_LIMIT` made the jitter much worse, on models too, with a lot of
slowdown; `NO_CAMERA_LERP` and `NO_EXACT_PROJ` no change (maybe slightly
less slowdown); `NO_LATEST_FACTOR` no fix, maybe worse models. So round
136's patches help rather than cause it, and turning the distance limit off
showing more wrong pairs says the problem is RT64's automatic matching
itself: with no IDs it pairs each matrix with one from last frame by
position and orientation, among draws that hash alike (combiner, other
mode, geometry mode, triangle count), and the tanks and their decals all
look alike.

The Android branch already solved this for the same game
(`src/game/interpolation_ids.cpp`, Android-only there because it hadn't
shown on PC; BT1 got the same approach from it): each queued model's Mtx is
traced to the float matrix or object it came from, and the queue walker puts
a gEXMatrixGroup with that address as ID (decomposed, always interpolated,
linear ordering) ahead of every matrix load, popped at its exit. Tanks,
built in two shared scratch matrices by `func_800AE184`, get their tank
object's address. Each bucket's list starts with a matrix load
(`btga_interp_bucket_start`), so the player tank's decal (its own bucket,
the hull's Mtx) loads the same way every frame, and RT64 patch `0009` pairs
an ID's extra transforms with its last one, so the decal never goes
unpaired. Both of those are written for exactly this decal flash.

Ported as is and enabled on PC: the file (the `__ANDROID__` switch
removed), the four hooks in the toml, the frame-clear call in
`widescreen.cpp`, and `lib-patches/rt64/0009-linear-ids-pair-extra-transforms.patch`
(the same file name and contents as on the Android branch, so a merge
doesn't conflict). Not ported: the Android branch's intro nuke-flash rect
aspect change (Android-only there too). Round 144's switches patch
(`0020`) is removed.

Verified here: builds, all four hooks land, RT64 applies `0009` with our
other patches; the intro, a story cutscene and mission 1 run, and in 16
frames of driving and turning the decal stays on. The sandbox runs at about
11 fps with software Vulkan, so the owner's test decides.

## 2026-10-24, round 144: round 143 reverted; switches to find the decal flicker

**Round 143 result (owner, Windows):** worse. The tank logo decal still
flashes in game, the decals coming loose and jittering off the tanks in the
intro cutscene are back, and heavy sequences lag. Reverted (the step is
left as measured again). The pacing log with it:
- steady stretches: 150 frames at 2 VIs, frame interval 26-42 ms, raw step
  0.79-1.25 (wider than the 0.63-0.84 before round 138, scaled: about
  +/-25% now);
- busy stretches: 27-29 fps, some 3-4 VI frames, intervals up to 66-92 ms.

So a steady stream of 2-VI frames comes with a step that varies a lot, and
snapping it makes things worse, as round 130/131's A/B already showed.

**What the clip shows** (owner's 60 fps capture of gameplay): driving, the
decal is missing in 8 of 24 consecutive frames, in runs of up to 6, while
the tank body is drawn every frame. RT64 draws a ZMODE_DEC pixel only
within a small depth tolerance of what's there (RasterPS.hlsl), so the
decal and the body are at different depths when it's missing. Decals
coming loose in the intro is the same thing seen from further away.

**Not round 142:** the screen filter and bloom patches only change the VI
(final picture) pass; nothing in the 3D or the interpolation.

**Suspects:** round 136's interpolation patches from BT1 (only in effect
above Original framerate), whose effect could have grown with round 138
(4/3 more motion per frame): 0011/0013 refuse to pair transforms more than
256 units apart (so a decal can stay uninterpolated while its tank is
interpolated), 0012 takes the rate from the latest VI factor, 0014 replaces
the projection estimate on in-between frames, 0015 interpolates the camera
as a camera.

**Test build:** `lib-patches/rt64/0020-interpolation-ab-switches.patch`
(temporary) turns each off with an environment variable:
`BTGA_RT64_NO_MATCH_LIMIT` (0011 and 0013), `BTGA_RT64_NO_LATEST_FACTOR`
(0012), `BTGA_RT64_NO_EXACT_PROJ` (0014), `BTGA_RT64_NO_CAMERA_LERP`
(0015). First check for the owner: Framerate Original (no interpolation at
all). Builds here; to be tested on Windows.

## 2026-10-24, round 142: Screen Filter and Bloom (from the Sin and Punishment port)

Owner's request: the Screen Filter (CRT, Scanlines, LCD) and Bloom options
from snprecomp, also in the Turok Rage Wars port.

- `lib-patches/rt64/0018-screen-filters.patch` and `0019-bloom.patch`,
  copied unchanged from snprecomp (the Turok copies are identical). Same
  RT64 commit as ours, and they apply on top of our 0001 and 0011-0015
  (snprecomp's 0016/0017 aren't needed). The CRT filter is based on Timothy
  Lottes' CRT shader and the LCD filter on LCD3x by Gigaherz, both public
  domain.
- Screen Filter and Bloom at the end of the Graphics tab
  (`btga::config::add_graphics_options`, src/main/game_config.cpp). Off by
  default, to keep the game's look unless chosen. They're passed to
  `RT64::setScreenFilter` / `setBloom` from the options' change callbacks
  (which also run when the settings load, and when an unapplied change on
  the Graphics tab is cancelled).
- `cmake/ApplyLibPatches.cmake` now also runs `git clean -fdq` after the
  reset, as snprecomp's does: the bloom patch adds new files, and on the
  next reapply they would block `git apply` ("already exists").

Verified here: both options show and save; CRT and Bloom High show in game
(shadow mask and scanlines on the title screen, glow on the bright parts).

## 2026-10-24, round 141: GameShark and Action Replay codes on their own tab

Owner: better after round 140 but still a little slow. The stock codes stay
on the Cheats tab (14 options, now without a heading) and the GameShark and
Action Replay codes move to a new Hacks tab (51 options, with the two
headings), so each tab is shorter to lay out. The Hacks settings are saved
in hacks.json; GameShark/AR choices made in round 139-140 builds (saved in
cheats.json) don't carry over.

## 2026-10-24, round 140: the Cheats tab was laggy

Owner report: the Cheats menu is very laggy. Measured with a timer around
RmlUi's Update() (temporary, removed): on the Cheats tab, hovering gave
frames of up to 33 ms (average 3-6 ms) here, against under 1 ms on the
other tabs.

Cause: hovering an option shows its description, and setting the text
replaces the description element's children, which makes RmlUi 6.0 lay out
the whole document again (Element::DirtyLayout always dirties the
document). That's cheap on a short tab; the Cheats tab has 65 options, and
the seven 20-choice pickup pickers alone were 140 wrapping radio buttons
(33 ms with them, 10 ms without). Hover events also fire for each child the
mouse crosses, so one movement set the same text several times. With the
description update skipped the worst frame was under 1 ms, which confirmed
it.

Fixes (RecompFrontend patches):
- 0012 (replaces round 139's radio-wrap patch): enums with more than 8
  choices are a dropdown (the library's Select) instead of a radio row.
  Select gets a focus callback so the description still follows controller
  focus.
- 0013: the description is only set when its text changes.

Result here: average 0.4 ms while moving over the list, and one frame of
about 7 ms (this sandbox's CPU, shared with software Vulkan) per new
option hovered. Dropdown picks save and reload. Block layout for the option
rows was tried (12 -> 8 ms) and left out: it would change every tab.

## 2026-10-24, round 139: Cheats tab (stock codes, GameShark and Action Replay)

Owner's request: a Cheats tab like the Turok Rage Wars and snprecomp ports,
with toggles instead of typing codes, split into the game's own codes and
cheat-device codes so players know what to expect.

**Which codes are this game's.** The owner's list mixed in BattleTanx 1
material. The code screen (func_800D0070) compares the text with a table of
33 strings at 0x80121C3C and switches on the match; the 14 retail codes are
there (TRDDYBRRKS, 80DYS, HPPYHPPY, RCKTSRDGLR, WRDRB, PRSSTNCFTM, BRNCSSTS,
DRMWVR, NNKNHCKS, DR1NKM3, SHR1MP, T0MTHMB, M1N1M3, PYGMY), plus "?"
placeholders and DCPTC* cinematic-test codes. The rest of the list (THRTN,
SRTHMB, DPPCKTS, ...) is not in the table, and the 40 ten-letter stage
passwords didn't come up either (10-letter entries go to the password check,
func_800E944C, not checked further). So: 14 stock toggles. Each sets the
flag its code flips: 0x80125AB0-0x80125ABC (bytes), level select at
0x80117F48 and custom gangs at 0x80121CC0 (halfwords). On, the flag is kept
set; off clears it once, so typing a code still works with the toggle off.

**GameShark and Action Replay codes** are this ROM's: every code address
lines up (the AR "2400" codes land on the stores of the ammo/counter fields,
the tank-size float at 0x800718F4 is 1.0, the boss name at 0x80075008 reads
"TANK..."). Two kinds:
- Memory writes (types 80, 81, D0-D3, 50), applied by `btga_cheats_frame`
  each pass of the controller thread's loop (func_800988E8, 0x80098A08,
  which runs on the menus too). Codes on the game's fixed tables put the
  original bytes back when turned off. 81 writes go in as two bytes (some
  of the player-weapon codes use odd addresses). Addresses past the first
  MB (Tank Bucks 0x80236A9F, player weapons 0x801AD...) are in the game's
  bss (0x80127E30-0x803B17B0, cleared by the entry point), so they're the
  same as on the N64.
- Writes to code (most AR codes, 11 GS codes). The recompiled code doesn't
  read instructions from RDRAM, so each is a hook in the toml: the changed
  instruction becomes a nop plus a hook that runs the original or the
  cheat's version (`btga_cheat(n)`), and the two branch nops (0x80082854,
  0x8009C624) are hooks that jump where the nop'd code would. The jump
  table codes (Jam Radar, the pickup modifiers) rewrite table entries,
  which the recompiled switch ignores (it switches on the index), so their
  hooks change `jr_addend_*` before the switch. Hook placement checked in
  N64Recomp: hooks are emitted after labels and inside both copies of a
  delay slot, so the nop+hook pairs in delay slots are right. Regenerated:
  the only differences are the hooked instructions.

Left out: the GS codes that set the stock flags (same as the toggles), the
duplicate "All Tanks All Campaigns" list (the same writes as the repeater
version) and Levitate (needs the GameShark's button).

**Menu.** Headings with a note line (lib-patches/RecompFrontend/0011, new
`add_option_heading`), and radio rows that wrap (0012) for the 20-choice
pickup pickers (replaced by dropdowns in round 140). RecompFrontend patches start at 0011 so they don't clash
with the Android branch's 0001-0005.

Verified here (Linux, lavapipe under Xvfb): the tab, headings and wrapping
render; Level Select from the toggle gives the campaign map's level choice;
Invincibility holds under fire; Tank Bullets Infinite Ammo keeps the
counter at 100 while firing (95 after five shots without it). Tank Size
takes effect on the next tank made (func_8008AE04 copies the float into
the tank at 0x4C0). An offline test of the memory-code engine (toggles,
restore, repeat, conditional, odd addresses, pickup mapping) passes. The
other code-changing cheats are compiled and placed as above but not played.

## 2026-10-17, round 138: the game ran at 3/4 speed (osClockRate never scaled)

**Confirmed in game (owner, Windows):** plays well and is much smoother.

Found in the BattleTanx 1 port (same libultra and runtime), confirmed here
in this ROM:
- Game timers convert osGetTime() ticks to time by dividing by
  `osClockRate`, a u64 at `0x80126E50` (read in func_800BF80C at
  0x800BF99C, the frame-rate governor func_80099FE8, and others).
- It is 62,500,000 in the ROM. The game's own `osInitialize` (0x80105B10)
  ends with `osClockRate = osClockRate * 3 / 4` (`__ll_mul` by 3 at
  0x80105CE0, `__ull_div` by 4 at 0x80105CFC, stored at 0x80105D10),
  giving 46,875,000, the CPU count rate that osGetTime() runs at.
- The runtime replaces `osInitialize` (N64Recomp's built-in ignored list)
  and never touches the game's copy, so it stayed at 62.5 MHz: one VI came
  out as 0.375 units instead of 0.5, and every timer ran at 3/4 speed.

Round 89's note that 0.75 per 30 fps frame "matches hardware" was this
mistake. It also explains rounds 125-131 and 127: the shield flash, turn
limit, deadline and score-screen counts used `(int)step`, which is 1 at the
intended 1.0 per frame and was 0 at 0.75.

**Fix:** a hook in the boot function `func_8009ED9C` right after its
`osInitialize` call (`before_vram = 0x8009EDB4`) calls
`btga_init_clock_rate`, which applies the same `* 3 / 4`. The frame-step
snapping (`kViUnits`) is now 0.5 per VI. Round 131's fractional-step fixes
and round 127's score-screen guard stay: at a steady 1.0 they match the
game's own code, and they cover host-clock wobble (a step just under 1.0
would truncate to 0 for a frame).

Verified: regenerated (by round 136's auto-regeneration), the hook lands
right after `osInitialize_recomp`, and the Linux build compiles. Not yet
played: everything in game (driving, turning, firing rate, timers,
cutscene and intro pacing) should be about 4/3 faster than before.

## 2026-10-15, round 137: controller default: Z on the right trigger, R on the left

Owner's request: the main gun (N64 Z) on the right trigger by default.
RecompFrontend's defaults put Z on the left trigger and R on the right;
`src/main/main.cpp` now swaps them at startup through the library's own
`recompinput::set_default_mapping_for_controller` (must run before the
defaults are first read, so it's the first thing in `main`). No library
patch. Players' saved bindings are kept: this applies to a new setup or
Reset to Defaults. Keyboard defaults unchanged. Builds and starts here.

## 2026-10-15, round 136: interpolation fixes from the BattleTanx 1 port; regenerate on config changes

The BattleTanx 1 port (same engine, same RT64 commit `43373749`) wrote up
fixes that apply here (`docs/GA_PORT_NOTES.md` in wootbeer/btrecomp). Its
RT64 `0001` is byte-identical to ours.

**RT64 patches** (`lib-patches/rt64/`), all for RT64's frame interpolation
(Refresh Rate above the game's 30 fps; no effect at Original). Numbered
0011-0015 so they sort after the Android branch's 0002-0010 and can't
collide with them on a merge; same relative order as in BT1:
- `0011-auto-match-max-distance`: automatic matching no longer pairs
  look-alike objects more than 256 units apart (one entering and one
  leaving the draw range flew across the screen on in-between frames).
- `0012-vi-rate-from-latest-factor`: the game's rate comes from the latest
  VI count, so mixed 2/3-VI frames (loads, busy scenes, the intro) no
  longer switch interpolation off and on.
- `0013-id-match-max-distance`: the same 256-unit limit for matching by
  ID. No effect here yet (no interpolation IDs on this branch); kept so the
  set matches the one BT1 tested.
- `0014-exact-projection-for-estimated-view`: in-between frames now use a
  projection that gives the game's exact view-projection, as round 122's
  `0001` already does for real frames, so effects drawn against geometry
  stop failing the depth test between frames (BT1's explosion flashing).
- `0015-camera-view-interpolation`: the camera is interpolated as a camera
  (rotation slerped, position lerped) instead of entry by entry, which
  threw a chase-camera's tank sideways on in-between frames during turns.
  Falls back to the old blend if the matrix doesn't decompose.

Checked against what was already fixed: `0001` still applies first and its
real-frame path is unchanged (`0014` only replaces the estimate used on
in-between frames). Round 131's smoothness fix was in game timing
(`frame_dt_fix.cpp`), untouched.

**Build:** `CMakeLists.txt` now reruns N64Recomp (target
`RecompiledFuncsGen`) when `battletanxga.us.rev0.toml` or the symbol file
changes, once `RecompiledFuncs/` exists and the ROM is in place. The
regenerated files are BYPRODUCTS, so they recompile in the same build; the
executable also waits for it, since `register_overlays.cpp` includes
`recomp_overlays.inl`. The first build after this regenerates once.

Verified: all RT64 patches apply in order, a no-change rebuild does
nothing, touching the TOML regenerates and relinks, and the Linux build
compiles. Interpolation not yet checked in game.

Not taken from BT1: its interpolation-ID lessons (they apply to the
Android branch's `interpolation_ids.cpp`, not on this branch).

## 2026-10-12, round 135: widescreen HUD edges on Vulkan (Linux, Steam Deck)

Found while porting BattleTanx 1 and on the Android branch
(`claude/modest-ramanujan-s0wyga`): with Vulkan, the parts of the HUD that
the widescreen anchoring moves past the left edge could vanish. Round 104
widens the scissor for anchored draws, so some scissor and fill-rectangle
coordinates start left of the image (negative x). Direct3D 12 (Windows)
clips such rectangles; Vulkan requires them inside the target, and a
driver may drop whatever is drawn with them. The Linux / Steam Deck build
uses Vulkan, so its widescreen HUD was likely broken there.

Fix: the Android branch's two plume patches (plume is RT64's graphics
layer, a submodule inside rt64), clipping the rectangles the way D3D12
does:
- `lib-patches/plume/0003-vulkan-clip-negative-scissors.patch`
- `lib-patches/plume/0004-vulkan-clip-clear-rects.patch`

Kept under the same names as on the Android branch so a later merge doesn't
duplicate them. Patching a submodule nested inside another needed the
Android branch's `cmake/ApplyLibPatches.cmake` (taken as is): it takes the
submodule folder, records the applied set in a stamp and resets and
re-applies when that set changes. `CMakeLists.txt` now also applies
`btga_apply_lib_patches(plume lib/rt64/src/contrib/plume)`.

Verified: both patches apply, a second configure applies nothing, and the
Linux build compiles. Windows is unaffected (Direct3D 12 by default). Not
yet checked on a Steam Deck.

## 2026-10-06, round 134: Proton crash report; better crash logs; Linux package

**Report.** A tester on SteamOS gets a crash at startup under every Proton
version:
```
Exception: unhandled exception
Fault offset: 0xce87
Not in a recompiled game function.
Game functions on the stack: func_8010C63C, func_800F6650, func_8010C63C, func_8010F5F0
```
The exception wasn't one the handler names, and the log had no code or
module, so the cause can't be told. A small offset outside the game code
suggests a system DLL raising it -- typically a C++ exception thrown by
something the game called. (The stack scan is best effort:
`func_8010C63C`/`func_8010F5F0` show up in every report so far.)

**Crash logs now say what failed** (`src/main/crash_handler.cpp`):
- the exception code always, and names for breakpoint, privileged
  instruction, fast-fail and uncaught C++ exceptions
- the module the fault is in (file name only, no folder)
- for an MSVC C++ exception (`0xE06D7363`): the thrown type and, for a
  `std::exception`, its message, read from the throw information
  (guarded by `__try`)
- the `std::terminate` handler (`main.cpp`) now also writes
  `crash_log.txt` and shows the crash message; before, release builds lost
  it with no console

The Windows code was compile-checked here against MinGW's Windows headers
(warnings on); the Linux build compiles and runs.

**Linux package** (`tools/package-linux.sh`): binary (stripped), a
launcher script that runs it from its own folder, assets, licenses. The
binary needs glibc 2.38+, SDL2, GTK 3, FreeType and Vulkan from the system
(all on SteamOS). Built and smoke-tested here up to window creation (no
GPU); not yet run on real hardware.

## 2026-10-05, round 133: own UI font and icons; licensing; build paths

**UI assets.** The launcher/config icons and primary font had been copied
from BanjoRecomp (round 86). Now:
- **Icons:** 11 new SVGs drawn for this project (`tools/make_icons.py`
  generates `assets/icons/`): angular, chamfered shapes, and an N64-style
  controller. `Arrow`, `Plus` and `Port` were unused and are gone.
- **Font:** Exo 2 (SIL OFL 1.1, `assets/EXO2_LICENSE.txt`), a variable
  font like Inter, with similar metrics, so layouts shouldn't shift.
  Registered as family `"Exo 2"`, its internal name.
- Noto Emoji and PromptFont stay: RecompFrontend loads them by name, and
  neither is BanjoRecomp's (Google; Yukari Hafner). Noto Emoji's license
  now has its own file. LatoLatin (unused since round 86) and the RmlUi
  sample-font license file are removed.

**Licensing.**
- `patches/include/` held 51 of the original N64 SDK headers, marked as
  proprietary SGI/Nintendo source. Replaced with a short `ultra64.h` of our
  own declaring only what `patches/*.c` uses (integer types, `osViBlack`,
  `osViSwapBuffer`). The recompiled patch output is byte-identical.
- The release zip now carries the third-party license notices
  (`licenses\` in the zip): the runtime, N64Recomp, RT64 and its libraries,
  RmlUi, lunasvg, FreeType, SDL2, the DirectX Shader Compiler
  (`licenses/DirectXShaderCompiler.txt` in the repo), and others.
- Checked the early (2026-09-27) note about two archives containing the
  ROM: no branch or tag holds them and GitHub doesn't serve those commits.

**Build paths.** Source paths reached the exe through `__FILE__` (asserts
and log messages in the runtime, sljit, recompui). `CMakeLists.txt` now
passes `-ffile-prefix-map=<repo>=.` (`/clang:` form for clang-cl, both
slash styles), so they're relative. Release builds have no debug info, so
no PDB path is embedded either.

**STATUS.md:** older entries no longer name battle-tanx-recomp,
VPW64Recomp or GGA-Recomp.

## 2026-10-05, round 132: cleanup pass

No behaviour changes; the build is verified in the sandbox.

- **Comments.** Removed mentions of other recomp projects that described
  how this one was started rather than what the code does, and stale notes
  ("not yet run", "no source yet", PROGRESS.md item numbers). Kept the
  line in `src/main/main.cpp` saying where the launcher assets come from
  (BanjoRecomp, GPL-3.0), since that's provenance.
- **Removed** `BattleTanxGASyms/battletanxga.us.rev0.{renamed_ignored,
  div_hooks,instruction_patches}.toml`, merged into the main config in
  round 20 and unused since. Rewrote `BattleTanxGASyms/README.md` and
  `patches/README.md` (the USA boot race never needed a patch: the
  runtime provides `osContInit` and the VI manager).
- **Docs.** `BUILDING.md` rewritten for the current process (WSL for the
  MIPS patches on Windows, release packaging, troubleshooting).
  `PROGRESS.md` rewritten as current status, known issues and next steps.
  This file now opens with an overview.
- **Warnings.** Our sources are clean under `-Wall -Wextra`: unused hook
  parameters unnamed, an unused constant in `widescreen.cpp` removed, and
  `recomp::start`'s config lists every field.

## 2026-10-05, round 131: round 125's step snap reverted; proportional fixes instead

**Round 130 result.** The user's A/B test, at their usual higher framerate:
**B (snap off) is "way smoother, not even close"**. The pacing log shows
why:
- Gameplay runs a steady 30 fps (frame interval 28-38 ms, average 33.6).
- The raw frame step at `0x80219488` is **0.63-0.86 per frame, about
  0.75**, not the ~1.0 round 125 assumed.
- Round 125 rounded `step/0.5` to whole VIs, so it flipped between 1 and
  2 VIs (0.5 and 1.0) on alternate frames. Everything moved by that step
  lurched at half and full speed in turn, which shows most when turning
  the camera.

**What the wrong assumption affected:**
- Round 125, and the step-site half of round 127's audit (which assumed
  1.003 per frame).
- **Not** round 127's score-screen fix: that uses dt at `0x803A5948`,
  0.75 per frame, and is confirmed in game.
- Not rounds 122, 124 or 129, which don't touch the step.

**Re-audit of the 31 step sites at 0.75:**
- Most multiply by large constants (x728, x512, x512x3, x255/30,
  x255/45) and are fine.
- Plain `(int)step` gives 0 at 30 fps (about 1 on hardware, where
  gameplay ran around 20 fps with step ~1.1):
  - `func_800F11D0`: the shield-flash life; flashes never die
  - `func_80087DF4`: an angle turn limit of `(int)step << 10`, masked
    `& 0xFC00`; the angle never turns
  - `func_80088030`: a deadline at object `+0xC` extended by
    `(int)step`
  - These three were helped, unevenly, by round 125's flipping step.
- Data-dependent sites, `int x step` (`func_800D2B44`, `func_800DB850`,
  `func_800E3460`, `func_80087A80`, `func_800A6C20`, `func_800F708C`),
  are left alone: fine for any integer factor of 2 or more.

**Fix** (`src/game/frame_dt_fix.cpp`). The step is left as measured, and
each stalled site uses the real fractional step, proportional to time as
the game intends and within about 12% of hardware's truncated rate:
- `btga_shield_flash_step`, before `0x800F1268`: subtract the real step
  (10.0 of life, about 0.44 s at 30 fps vs 0.5 s on hardware).
- `btga_turn_step`, at `L_80087E90`: limit = `step*1024`. The delay-slot
  mask at `0x80087E94` is patched from `0xFC00` to `0xFFFF`.
- `btga_deadline_step`, before `0x800885CC`: the real step, with the
  fraction carried per object (keyed by `$s4`).

`BTGA_NO_FRAME_STEP_SNAP` is gone; `BTGA_PACING_LOG` stays.

**Missing-function scan, without its prologue filter.** All code-built
(`lui`/`addiu`) pointers into other functions that miss a function start:
28 hits, none of them function entries. They are exception-vector code
the runtime replaces, audio/OS global data inside library symbols, and
coincidental data addresses. (`func_800F11D0`, a leaf function with no
prologue, is already a symbol.)

**Quit crash.** Both A/B logs ended with an access violation in
`func_8007A818` reading `0x80129494` on exit.
- `recomp::start` frees rdram (`VirtualFree`) before returning, while the
  game's threads, never joined, are still running.
- Before round 128 that died silently; the new handler turned it into a
  crash box on every quit.
- The handler now treats a fault inside the 512 MB KSEG0 window (always
  mapped while running) as this shutdown race and exits quietly
  (`TerminateProcess` / `_exit`). Tested on Linux: freed-memory faults
  exit quietly, real faults are still reported.

## 2026-10-05, round 130: frame pacing log and A/B switches

**Reports this session:**
- **The Edge stun lasting forever.** Possibly not a real bug; the user
  will retest, ideally against an emulator. I traced the power:
  - `func_8008C5D8` handles the "EDGE POWER USED" case. It calls
    `func_800A5BD8` with descriptor `0x801151A4` (type 5), which spawns
    an object of type `0x17`.
  - Object handlers are registered by code into a 16-byte-per-type
    table at `0x80224A74`. Type `0x17` uses `0x800DC214`, `0x800DD82C`,
    `0x800DE7E8` and `0x800DDF04`; type `0x27` uses `0x800F83C0`, the
    mission 13 function.
  - `0x800DD82C`'s progress byte advances `trunc(p + step*255/30)`, about
    8 per frame, so each stage takes about 32 frames, as on hardware.
  - Not traced yet: where the stun is applied to and released from enemy
    tanks.
- **Motion slightly less smooth since about rounds 122-125.** Only while
  driving, mostly when rotating the camera. The suspects:
  - the frame-step snap (round 125), used by about 30 game sites
    including movement
  - the RT64 Expand/interpolation change (round 122)
  - the audio cap (round 124), least likely

**Added** (environment variables, read once at first use):
- `BTGA_PACING_LOG=1`: every 150 gameplay frames, from the governor
  hook, prints a `[BTGA PACING]` line with fps, VIs per frame
  (1/2/3/4+), the host frame-interval spread and the raw step range.
- `BTGA_NO_FRAME_STEP_SNAP=1`: skips the round 125 snap.
- `BTGA_NO_AUDIO_CAP=1`: skips the round 124 cap.

## 2026-10-05: rounds 127 and 129 confirmed

The user beat mission 13 (Eiffel Tower): no crash, and the score screen
now counts Kills into the total. Alt-tabbing in and out works. The
earlier alt-tab crash (in ntdll) was most likely the same mission-start
crash. `crash_log.txt` will tell if it recurs.

## 2026-10-05, round 129: mission 13 crash = merged function called through a pointer

**Round 128 result** (dev build, start of mission 13, Eiffel Tower): the
runtime asserted `Failed to find function at 0x800F83C0`
(`librecomp/src/overlays.cpp:368`). Release builds compile the assert
out and crash with the access violation instead.

**Cause.** The symbol table had `func_800F8264` (size 0x374) spanning a
second function:
- `func_800F8264` returns at `0x800F83B0`, followed by two data words.
- A new function with its own frame (`addiu $sp, $sp, -0x68`) starts at
  `0x800F83C0` and runs to `0x800F85D8`.
- Code at `0x800A29D8` stores `0x800F83C0` (and `0x800F85D8`) into a
  callback table at `0x80224CE0`; mission 13 calls it through that
  pointer.
- Direct calls are compiled to C calls, but pointer calls go through
  librecomp's lookup table, which only has symbol starts.

**Sweep.** I scanned every symbol for a stack-frame setup shortly after a
`jr $ra` (326 candidates), then kept only those the game stores as a
pointer (a ROM data word, or a `lui`/`addiu` pair in code). Unreferenced
merges are only ever reached by falling through, which already works.
Results:
- `0x800F83C0`: the crash.
- `0x800FF420` and `0x800FF480`: real functions merged into
  `__OsSchedInstall`. They sit, with it, in the callback table at
  `0x80126860`.
- `0x8010FFF8`: false positive. It's mid-way through `alInit`'s setup,
  and its single `lui`/`addiu` reference is a coincidence.

A wider check of all 1560 pointer targets that miss a function start
(jump tables included), filtered to function-like targets, finds the
same set.

**Fix** (`BattleTanxGASyms/battletanxga.us.rev0.syms.toml`):
- `func_800F8264` becomes 0x15C; new `func_800F83C0` is 0x218.
- `__OsSchedInstall` becomes 0x64; new `func_800FF420` is 0x60 and
  `func_800FF480` is 0xE0.
- The function count goes from 1577 to 1580, and the game builds.

`tools/scan_missing_functions.py` reruns the check (only the known false
positive remains). The user reports this crash also happens on
emulators, which may be a separate emulator issue; this one was ours.

## 2026-10-05, round 128: crash reporting (for the mission 13 crash)

**Bug report:** the game crashes at the start of mission 13 (Eiffel
Tower), which the user says also happens on N64 emulators. Event Viewer
shows an access violation inside the exe (offset `0x31c443` in the 0.1.0
release). A second crash, while alt-tabbing (possibly also at that
mission start), faulted in ntdll. A raw offset in a user-built exe can't
be mapped back from here.

**Crash handler** (`src/main/crash_handler.cpp`):
- Installed from `register_btga_overlays()` with N64Recomp's
  `section_table`.
- On Windows it's an unhandled-exception filter; on Linux, `sigaction`
  for SIGSEGV/SIGBUS/SIGILL/SIGFPE.
- It writes `crash_log.txt` (working directory, i.e. the exe folder) and
  stderr with:
  - the exception and module-relative fault offset (as Event Viewer
    shows it)
  - the game function containing the faulting PC (nearest recompiled
    function start; Debug builds' incremental-link `jmp` thunks are
    followed)
  - for memory faults, the N64 address accessed (host address minus
    rdram, which the per-VI scissor hook records via
    `btga_crash_note_rdram`)
  - game functions found in up to 64 KB of the faulting thread's stack,
    bounded by the thread's real stack top
- On Windows it also shows a message box pointing at the log, since
  Release builds have no console.

Tested on Linux with a fake function table and a deliberate out-of-range
read: it reports the function, the N64 address and the caller. The full
game builds.

## 2026-10-05, round 127: score screen Kills / Tanks Lost stuck at 0

**Context:** 0.1.0 is public (29 downloads, no issues filed yet). The user
reported 2-3 bugs; this is the first.

**Bug:** the end-of-level score screen counts up Score, the times and Tank
Bucks, but Kills always shows 0.

**Trace:**
- Labels at `0x8012013C`-`0x80120190`, used by overlay scripts at
  `0x80120F2C` (single player) and `0x8012105C` (two players).
- Each row is a label element (op 4) plus a value element (op 8) that
  reads through per-player pointer slots at `0x80120528`/`548`/`568`/
  `588`, set up by `func_800CEA50`:
  - Score: u32 at `0x803A65E0`
  - Kills: u16 at `0x803A65F0`
  - Tanks Lost: u16 at `0x803A65B8`
  - Tank Bucks: `0x803A65A0`
- The per-frame count-ups:
  - `func_800CF41C` / `func_800CF4E4`: Kills, players 1/2
  - `func_800CF5C8` / `func_800CF690`: Tanks Lost
  - Each adds `(int)dt` per frame (dt = `0x803A5948`) until it reaches the
    total (`0x803A6598` / `0x803A6648`), then sets a done flag.

**Cause:** dt is about 0.375 per VI. At 30 fps (2 VIs) `(int)0.75 = 0`,
so these counts never move. On hardware the slower RDP must run this
screen at 3+ VIs per frame, where `(int)dt >= 1`. The other count-ups
don't stall: Tank Bucks adds `(int)(rate*dt)` and `0x65D8` adds
`(int)(dt*3)`.

**Audit for the same pattern.** A scan of all recompiled code for loads
of the frame-time globals followed by a float-to-int conversion found 53
sites.
- **31 use the governor step** (`0x80219488`). Since round 125 that equals
  hardware's 1.003 per 30 fps frame, so they behave as on console. That
  includes the plain `(int)step` sites `func_80087DF4` and
  `func_80088030`.
- **22 use dt** (`0x803A5948`, 0.75 per 30 fps frame). Evaluated with their
  real constants:
  - fades x15; timers x2 / x3
  - score x200; other rates x50 / x400
  - Tank Bucks `rate*dt`: rate = total/120, at least 100
  - `func_800BE0BC` subtracts dt from a float timer, keeping fractions
  - all give >= 1 per frame or keep the remainder
- **The only stalling sites were the four count-ups fixed here.**
- **One data-dependent site to watch:** `func_800BDF34` (in
  `func_800BDDC8`, a 2D element animation) adds `(int)(s16 speed * dt)`.
  It would stall only for a speed of 1 in its data table.

**Fix** (`src/game/frame_dt_fix.cpp`): `btga_score_count_step`, hooked at
each routine's join label before the add (`0x800CF478`, `0x800CF534`,
`0x800CF624`, `0x800CF6E0`), makes a zero step 1 while dt > 0. The
existing clamp still lands each count exactly on its total, including 0.
At 30 fps the counts tick about 30/s, vs. roughly 20/s on hardware; only
the animation speed differs.

## 2026-10-03, round 126: going public for beta testing

**Round 125 result:** the build works with the precompiled icon resource.

The user wants the repo public and a Windows release for beta testers.

**Pre-publication checks (all commits on all branches):**
- No ROM or other game binary was ever committed. The largest blob ever
  is `assets/InterVariable.ttf` (880 KB). `RecompiledFuncs/`,
  `RecompiledPatches/`, `rsp/`, `*.z64` and patch build outputs have
  always been ignored.
- `src_probes/` holds only splat `GLOBAL_ASM` stubs; `syms/` holds
  addresses and names.
- No tokens or keys (scanned for GitHub/Anthropic/AWS/private-key
  patterns in the full `git log -p`).
- No temporary diagnostics left in `src/`. The only log line is the
  rare `[BTGA AUDIO] ... resyncing`.

**Release packaging** (`tools/package-windows.ps1`, run from Developer
PowerShell):
- configures and builds Release in `build-release/`, so the Debug dev
  build is untouched
- stages the exe, `SDL2.dll`, `dxil.dll`, `dxcompiler.dll`, `assets/`,
  README and COPYING
- zips them to `dist/BattleTanxGARecompiled-<version>-windows.zip`

Assets load from `assets/` relative to the working directory, which is
the exe's folder when launched from Explorer. `build-release/` and
`dist/` are gitignored.

## 2026-10-03, round 125: shield-hit flashes never go away (frame step just under 1.0)

**Round 124 result:** the audio stays in sync, the README is good, and the
fog looks right.

**Bug** (user screenshot): with the shield powerup, each hit's flash
(white translucent shards around the tank) never fully goes away, and
they build up over time.

**Trace:**
- "PICKED UP SHIELDS" (`0x80071D00`) is set in the pickup handler
  `func_8008ECB4`: the player's `+0x1DC` (shield) = 100.
- The damage code `func_8008BF5C` calls `func_800F0ED0` while the shield
  is up, spawning an object of type `0x39` (`func_800A18D0(0x39, 0x30)`)
  with life `+0x24` = 10.0.
- Its update (`0x800F11D0`) deletes it once `life <= step` and otherwise
  does `life -= (float)(int)step`, where step is the float at
  `0x80219488`.

**Cause.** `func_80099FE8` (the frame-rate governor) stores the step as
osGetTime() microseconds * 30 / 1e6, i.e. the frame time in 1/30 s.
- On hardware, a 30 fps frame is two 59.826 Hz VIs: step = 1.003,
  `(int)step` = 1, and the flash dies after about 10 frames.
- Here VIs are exactly 60 Hz: step = 0.99999, `(int)step` = 0. Life never
  drops and the flash is never deleted.

**Fix** (`src/game/frame_dt_fix.cpp`, hook before `0x8009A398`): snap the
step to whole VIs at the N64's rate, `round(step / 0.5) * 30 / 59.826`,
like the rounds 88-89 delta-time snap. Anything else that uses this step
now sees hardware values too.

## 2026-10-03, round 124: audio latency cap; round 117 reverted

**Audio delay bug** (user): after several levels, every sound played
several seconds late, possibly starting after skipping a cutscene
partway through. `queue_samples` (`src/main/main.cpp`) queued
everything into SDL's audio queue with no upper bound. When the game
delivers a burst faster than real time (likely when a skip fast-forwards
the sequencer), the surplus stays queued and every later sound plays
late by that much.

Fix: a latency cap in `queue_samples`.
- Over 500 ms queued (`audio_hard_cap_ms`): clear the queue at once (one
  blip, back in sync) and log `[BTGA AUDIO] <n> ms queued, resyncing`.
- Over 200 ms (`audio_soft_cap_ms`): drop incoming chunks until it's
  back under, so a small surplus drains without a gap.

Normal play keeps roughly 50-70 ms queued: the game paces itself
against `get_frames_remaining`, plus 2 VIs of headroom. So the caps
shouldn't trigger.

**Round 117 reverted** (user wants the game original). Round 122 found
the real flicker cause in RT64, so the doubled far plane and re-fitted
fog word are gone (`src/game/fog_fix.cpp` and its hooks). Fog and far
plane are the game's own again.

Kept, as compatibility fixes rather than behaviour changes:
- the frame-time snapping (rounds 88-89/106), which removes host-timing
  wobble hardware doesn't have
- round 108's far-plane guard for the cutscene camera's degenerate far =
  0 projection, which hardware's exact fixed-point clip tolerates but
  RT64's float clip doesn't

## 2026-10-03, round 123: app icon

**Round 122 result: fixed.** The distant buildings in the intro and
credits are steady in Expand. The user thinks the flickering smoke in the
credits is fixed too, which fits: it's distant, fogged geometry hitting
the same depth error.

**App icon** (user-supplied 128x128 RGBA badge, transparent corners):
- `icons/app.png`: embedded as `icon_bytes` by the existing CMake rule,
  which now also defines `BTGA_HAS_APP_ICON`. `set_window_icon()` in
  `src/main/main.cpp` decodes it with the `stb_image` RT64 already links
  and sets it with `SDL_SetWindowIcon` after the window is created
  (window title bar, taskbar, alt-tab).
- `icons/app.ico`: 16/24/32/48/64/128/256 px, the 256 px upscaled with
  Lanczos.
- The .exe icon (Explorer): `icons/app.res`, compiled here with `llvm-rc`
  from `1 ICON "app.ico"` and passed straight to the linker
  (`target_link_libraries`). Checked with `llvm-cvtres /MACHINE:X64`.
  - Two `.rc` attempts failed on the user's clang-cl + Ninja build, with
    rc.exe printing nothing: first a checked-in `icons/app.rc` with a
    relative path, then a generated one with an absolute path.
  - CMake's `cmake_llvm_rc` rule passes clang-only dependency flags
    (`-clang:-MD ...`) and a literal `-I SOURCE_DIR` through to rc.exe,
    so the `.rc` route is avoided altogether.

## 2026-10-02, round 122: distant flicker = RT64's view/projection decomposition in Expand (RT64 fix)

**User test:** the flicker happens only with Aspect Ratio **Expand**, and
it predates our widescreen work. Original is clean in every combination
of resolution, MSAA and framerate.

**Cause (RT64).**
- The game loads one combined camera x perspective matrix as
  `G_MTX_PROJECTION`. `RSP::matrixCommon` sees it's a view-projection
  (`isMatrixViewProj`: m33 not 0 or 1) and splits it with
  `matrixDecomposeViewProj`.
- When the aspect ratio is adjusted (or when interpolating),
  `ProjectionProcessor` renders with `view x proj` rebuilt from those
  parts. In plain Original, the game's own matrix is used.
- The decomposition takes the depth term from a single element ratio,
  `p[2][2] = vp[0][2] / -vp[0][3]`: the x component of the camera's
  forward axis over itself, both quantized to 1/65536. The log showed
  that component around 0.11, drifting through 0.0027 -> -0.0027 as the
  camera turns.
- Simulated with the game's numbers, the rebuilt matrix's depth error
  is 1e-5 to 1e-3, jumping with the fixed-point rounding every frame.
  RT64's simulated far clip (0.998) and the fog band (~0.0025 deep)
  sit right there, so the distant, heavily fogged buildings flick in
  and out.

**Fix** (`lib-patches/rt64/0001-expand-exact-view-projection.patch`):
- `ProjectionProcessor::processScene`: when the projection wasn't
  interpolated or replaced by the debugger camera, Expand scales column
  0 of the game's own view-projection matrix. That's exactly equivalent
  to scaling the projection's x column, and involves no decomposition.
- `matrixDecomposeViewProj` (still used for interpolation): `p[2][2]` is
  now a least-squares fit over the three rotation rows. Its simulated
  error is about 1e-6.

**Applying it.** `lib/rt64` is the upstream submodule, so the fix is a
patch file. `cmake/ApplyLibPatches.cmake` (`btga_apply_lib_patches`,
called before `add_subdirectory(lib/rt64)`) applies every
`lib-patches/<submodule>/*.patch` with `git apply --ignore-whitespace` at
configure time. It skips a patch that already reverse-applies, and was
tested fresh, re-run and on CRLF working trees. The submodule pointer is
unchanged; the user's `lib/rt64` will just show as modified. Worth
offering upstream.

Round 117's fog/far change stays for now (the user is happy with the
fog). It can be revisited once this is confirmed.

## 2026-10-02, round 121: rounds 119-120 reverted; renderer-setting experiments

**Round 120 result:** peak display-list buffer use was 0x3110 bytes,
nowhere near the 0xADE0 cut-off, with no cut-offs. Like the round 119
pools, it isn't the cause. Both changes are reverted, so the game's
memory layout is original again.

The round 118 diff's toggling objects (small 4-vertex quads, several on
the same frames) were most likely ordinary short-lived effects (muzzle
flashes, sparks), not the flickering buildings.

Next: the user tries renderer settings on the same scene, with no build
needed, to split game from renderer:
- aspect ratio Original (no widescreen cull widening or projection
  widening)
- native resolution with MSAA off
- framerate Original

## 2026-10-02, round 120: queued draws cut off by the 0xAEE0-byte display-list buffer

**Round 119 result:** still flickering. `[BTGA POOL]` showed the pools
nowhere near full: peak 534/2288 items, 93/300 meshes, matrix 0x480 of
0xC000, and no drops. So the round 119 relocation is reverted.

**Cause.** The queue consumers `func_8007B65C` and `func_8007B8EC`
compare the display-list write head (`G+0xC8`) against `buffer base +
0xADE0` before each queued draw (`0x8007B75C` / `0x8007B9FC`). If it is
past that, they **return -1 and drop the rest of the queue**. The
per-frame buffers, set up in `func_80079CB8` (descriptor `G+0x90+i*16`,
+4), are only `0xAEE0` bytes each, at `0x801420C0` and `0x8014CFA0`. So
on busy frames (smoke, particles, widescreen's wider view) the last
queued draws, the distant scenery, were cut. The end-of-frame check in
`func_8007A0A0` (`0x8007A188`) compares against `0xAEE0` but takes no
action.

Descriptor layout, for reference:
- +0: root list `0x80157E80 + i*0x100`
- +4: display-list buffer
- +8: 1 KB secondary list `0x801418C0 + i*0x400`
- +0xC: matrix buffer `0x801298C0 + i*0xC000`

**Fix** (`src/game/dl_buffer_fix.cpp`):
- Hook before `0x80079E9C`: the two buffers become `0x80C40000` and
  `0x80C80000`, `0x40000` bytes each. That's unused extended RAM below
  mods (`0x81000000`), and RT64 masks display-list addresses to 16 MB.
- Instruction patches at `0x8007B6E0` and `0x8007B97C`: the cut-off
  `ori $v0, $zero, 0xADE0` becomes `lui $v0, 0x3` (0x30000).

Nothing else refers to the old buffers.

Temporary `[BTGA DLBUF]` diagnostic, every 120 frames:
- peak buffer use, from the end-of-frame check (hook before `0x8007A194`)
- frames past the old cut-off
- queue cut-offs (hooks at the consumers' exits `0x8007B8B8` /
  `0x8007BCB8`, `$v0 == -1`)

## 2026-10-02, round 119: distant objects dropped by full per-frame draw pools

**Round 118c result.** The display-list diff is clean now. Per-object
PRIM/ENV changes are just particles fading. The real finding is that
**whole objects drop out of the game's own display list** for one or a
few frames and then come back:
- small meshes, mostly 4-vertex/2-triangle quads plus an
  8-vertex/4-triangle one, each a `G_MTX` + `G_DL`
- several at once, on the same frames (515, 526, 690, 697, 701, 759),
  while the camera pans smoothly

So this was never RT64. (Round 114's "identical every frame" counted
calls into the mesh-draw routine; the drops happen inside it.)

**Cause.** `func_8007B1F0` doesn't draw. It queues the mesh in per-frame
pools that `func_8007B65C` walks (by pointer, from the hash table at
`0x801777E0`) to build the display list. `func_8007B03C` empties the
pools each frame. It returns -1 and **drops the draw** when:
- the draw-item pool is full: `0x8F0` (2288) x 24 bytes at
  `0x80168090`, count `0x80168080`, check at `0x8007B254`
- the mesh-entry pool is full: 300 x 28 bytes at `0x80175710`, count
  `0x80168084`, check at `0x8007B308`
- the 0xC000-byte matrix buffer is full (check at `0x8007B27C`)

What gets dropped depends on submission order and on what else (smoke,
particles) was queued that frame. So groups of distant objects blink
together. Widescreen's wider cull queues more objects.

**Fix** (`src/game/draw_pool_fix.cpp`). Both pools move to unused
extended RAM, with larger limits. The patch segment at `0x80801000`
holds only 124 bytes, and mods start at `0x81000000`.
- Items: `0x80C00000`, limit `0x2000`. Instruction patch at
  `0x8007B254`; hook before `0x8007B3A8` sets `$v0`.
- Mesh entries: `0x80C30000`, limit `0x800`. Instruction patch at
  `0x8007B308`; hook before `0x8007B344` sets `$a2`, after it was used
  for the hash table address.

The block `func_8007B020`/`func_8007B030` hand out (`0x80168090`, size
`0x44E50`) is general scratch for other code and stays where it is.

Temporary `[BTGA POOL]` diagnostic:
- at the reset (`0x8007B054`): last frame's item/mesh counts, peak
  matrix use, and drops by reason (pool full at the common exit
  `0x8007B464`)
- every 120 frames: peaks against the new and old limits

If the matrix buffer turns out to be the limit too, that's next. The
round 118 diff diagnostic and its hooks are removed.

## 2026-10-02, round 118c: diff diagnostic ignores per-frame buffer addresses

**Round 118b result:** valid walks this time. 3D frames have about
6,000-8,700 commands and 1,700-2,400 triangles, with no `G_BRANCH_Z` or
`G_CULLDL`. But the diffs were swamped:
- Matrix (and other per-frame buffer) addresses are physical (segment 0,
  e.g. `0x00129D40` vs `0x00135D40` on alternate frames), and only KSEG0
  ones were blanked.
- So every frame differed by about 100 commands, and most frames
  exceeded the 300-edit cap.

Physical and KSEG0 addresses are now blanked for `DL`, `MTX`, `VTX` and
`MOVEMEM`, and colour/depth image addresses always. Texture addresses
are kept, since textures are static. The edit cap is back up to 600.

## 2026-10-02, round 118b: diff diagnostic moved to the scheduler's task loads

**Round 118 result:** the walk was broken and slowed the game badly:
- Most frames read 160k "commands" and 0 triangles.
- The frame clear sits in a small sub-list that alternates between
  `0x80157EE8` and `0x80157FE8`, not at the start of a contiguous frame
  list. The walk from there ran on through zeroed memory.

The diagnostic now hooks the scheduler's four `osSpTaskLoad` calls:
- `0x800A151C` in `func_800A140C`
- `0x800A163C` and `0x800A1690` in `func_800A15F0`
- `0x800A1824` in `func_800A17F0`

There, `$a0` is the `OSTask` and the display list is complete. Only
graphics tasks (type 1) are walked, from `data_ptr` (+0x30), and a
reloaded (yielded) task is skipped. The command cap is lowered to 100k
and the diff's edit cap to 300. The frame-clear call is removed.

## 2026-10-02, round 118: frame-to-frame display-list diff diagnostic

**Round 117 result:** the fog looks fine, but the buildings still flicker.

**Credits video analysis** (user capture, 60 fps):
- The picture only changes every 2-5 display frames, with no in-between
  frames. So this isn't RT64 frame interpolation (no matrix groups are
  tagged, so RT64 auto-matches transforms when interpolating).
- The faint buildings right of the arch disappear for whole game frames
  at irregular moments (region mean drops to the sky value, texture
  detail gone) while the camera pans smoothly.
- That's not a far-plane or fog threshold being crossed (which would
  follow the smooth camera), and not dither grain.

Something differs in what the game sends on those frames. The round
112-114 diagnostics only counted draws and triangles, so a change in
order, render state, PRIM/ENV colour or vertex colours/alpha would not
have shown up.

Temporary `[BTGA DLD]` diagnostic (`src/game/dl_diff_diag.cpp`, called
from the frame clear hook in `src/game/widescreen.cpp`):
- At the start of each frame, walks the previous frame's display list
  from its clear onward and reduces it to tokens: command words, with
  per-frame RAM buffer addresses blanked, and each vertex load's
  colour/normal bytes hashed in.
- Prints a per-frame line: command and triangle counts, `G_BRANCH_Z` and
  `G_CULLDL` counts (RT64's `G_CULLDL` is a no-op), the fog word, and the
  first projection matrix's z/w columns.
- Prints a Myers diff against the previous frame's tokens (up to 8
  hunks).

## 2026-10-02, round 117: keep drawn geometry clear of RT64's far clip (far x2, fog re-fit)

**Round 116 `[BTGA MODE]` result.** The intro scene is almost entirely
plain two-cycle, fogged (`G_FOG`, fog blend in cycle 1), z-buffered
opaque geometry:
- no alpha-compare dither and no alpha noise
- colour-dither noise everywhere, which is per-pixel grain only
- decals on only ~30-90 triangles

Nothing renders with per-frame randomness that could drop whole objects.
Back to the fog/clip interaction: the flickering building looks hazy
when visible, so it is inside the fog band. Round 115 only pulled the
fog in (the user found it too close) and still left geometry at RT64's
clip line.

**Fix** (`src/game/fog_fix.cpp`):
- Double the far argument at every gameplay/cutscene `guPerspectiveF`
  call: hooks before `0x800A7640` (`func_800A72C0`), `0x800A7744`
  (`func_800A7664`) and `0x800D2B0C` (`func_800D25E0`). The game still
  culls at its own draw distance; only the depth mapping changes. Drawn
  geometry stays well short of the 1022/1024 clip, or is fully fogged
  when it reaches it.
- Re-fit the fog word to `gSPFogPosition(992.5, 997.5)` = `0x64009D80`
  (hook before `0x8007A688`). With the doubled far plane the fog keeps
  almost its original distances: about 1630 to 3300 units at the usual
  3400 draw distance, vs. 1655 to 3400.

On-screen x/y projection (also used CPU-side by `func_800ACCB4`) doesn't
depend on the far plane. The round 116 diagnostic is removed.

## 2026-10-02, round 116: fog change reverted; render-mode fingerprint diagnostic

**Round 115 result:** the buildings still flicker. The user also feels
the fog is very close, and isn't sure it was like that originally. So
the flickering building isn't at the fog/far-clip boundary: with fog
finishing before 0.998 it would have been invisible, not flickering.
The fog change is reverted (back to `gSPFogPosition(995, 1000)`).

What's known:
- the game sends identical geometry every frame
- whole objects vanish
- only certain ones (e.g. the building stacked on another)

So RT64 renders the same input differently between frames. Its
per-frame random seed (`initRand(frameCount, ...)` in `RasterPS.hlsl`)
drives alpha-compare dither and alpha/colour dither noise, and decal
draws use a depth-tolerance test.

Temporary `[BTGA MODE]` diagnostic (`src/game/render_mode_diag.cpp`,
every 3 s): walks the frame display list, counts triangles per distinct
(othermode H, othermode L, combiner, geometry mode) and flags
`AC_DITHER`, `AC_THRESH`, `ZDECAL`, `AD_NOISE` and `CD_NOISE`.

## 2026-10-02, round 115: distant flicker = RT64's early far clip inside the game's fog band

**Round 114 result.** Through the whole flickering intro shot the game
sends identical work every frame: 440 mesh draws and 1553 triangles in
both task display lists, with no draws gained or lost. The flicker is
renderer-side.

**Cause.**
- RT64 emulates the F3D microcodes' early far clipping by discarding
  every fragment deeper than 1022/1024, about 0.998 (`RasterPS.hlsl`,
  `simulateDepthClipF3D`).
- The game's fog, from `func_8007A250`'s `G_MOVEWORD G_MW_FOG
  0x64009D00` = `gSPFogPosition(995, 1000)`, starts at depth 0.995 and
  is only opaque at 1.0.
- So distant geometry was cut off while only about 60% fogged. The
  smallest depth difference, between frames or between stacked objects
  (the user's building-on-a-building in the credits), flipped it across
  the line.
- That explains the half-faded frames and the "wider area" once round
  110 raised the draw distance (more geometry reached that depth range).

**Fix** (`src/game/fog_fix.cpp`, hook before `0x8007A688`): the fog word
becomes `gSPFogPosition(994, 998)` = `0x7D008480` (multiplier 32000,
offset -31616), so geometry is fully fogged before it's discarded and
fades out instead of popping. Fog starts very slightly closer.

Also:
- Round 110's draw-distance pin is reverted; the game's own scene-start
  values and governor are back.
- The round 109-114 diagnostics are removed.
- Round 108's cutscene far-plane guard stays. It fixes a genuinely
  degenerate projection, though it wasn't this flicker.

## 2026-10-02, round 114: count draws per mesh, plus display-list triangle totals

Round 113 result for the intro's flickering shot: after the scene start
(frames 290-291), the set of (call site, mesh) drawn through
`func_8007B1F0` is constant (28) for about 4.5 s, with nothing added or
removed. Identical buildings share a mesh pointer, though, so a set can't
see one instance of a pair dropping out.

The diagnostic now counts draws per (site, mesh) and prints per frame:
- total calls
- draws gained/lost vs. the previous frame, per call site
- the triangle (+texrect) command count of both gfx task display lists,
  which catches any geometry change whichever code draws it

The user also notes that in the credits only a building standing on top
of another building flickers, which suggests a different kind of object
(or overlapping geometry).

## 2026-10-02, round 113: tag every mesh-draw call site

The round 112 `[BTGA OBJ]` log was empty with the current build: the
intro never draws through `func_800AF978`. Its buildings come from
another drawer. There are 31 call sites of the shared mesh-draw routine
`func_8007B1F0` in 17 functions. Each now gets a site-tag hook before its
`jal`, and the routine's entry records (site, mesh `$a0`). Every frame
prints the total drawn, the number added and removed, and the call sites
whose set changed. A heartbeat line also prints every 60 frames, so an
empty log can't be mistaken for a broken one.

## 2026-10-02, round 112: per-frame map-object diagnostic

Round 110/111 results:
- The green theme is approved.
- `far_var=5000` is confirmed.
- The flicker now affects a **wider** area: more distant objects are
  drawn and they flicker too.

So it isn't the distance cut-off. Whatever goes wrong applies to distant
objects generally: either a later game-side per-object decision (LOD at
1000/1700, or the per-player visibility bits in `func_800AF978`), or
renderer-side (e.g. the very steep fog band).

Temporary `[BTGA OBJ]` diagnostic. A hook before `func_800AF978`'s
per-mesh draw call (`0x800AFCD4`) records (object record `$s0`, chosen
LOD mesh list `$s3`). From `btga_frame_dt`, every frame prints:
- the number of objects drawn
- the number added or removed vs. the previous frame, and LOD changes
- the cull-record camera position

If the set churns while the camera barely moves, it's the game; if it's
stable, it's the renderer.

## 2026-10-02, round 111: green UI theme

User request: change the blue-tinted launcher/config UI to green. In
`src/main/theme.cpp` (called from `main()` before the UI exists),
`btga::apply_theme()` re-applies every blue-tinted recompui theme colour
with its green and blue channels swapped. That keeps brightness and
contrast and moves the hue from blue to green. The affected colours are:
- Background1-3, BGOverlay, ModalOverlay, BGShadow2
- Primary* (the launcher title and highlights)
- Elevated*
- the A* accent

The warning, danger, success and player colours are unchanged. Neither
`recomp.rcss` nor the launcher has hard-coded colours, so everything
goes through the theme.

## 2026-10-02, round 110: draw distance pinned at the governor's maximum

The round 109 `[BTGA PROJ]` log showed what round 108 got wrong.
- The intro's 3D runs on the **gameplay** engine, with the draw distance
  at 3400 / 3450 / 3550 and resetting to 3400. The cutscene camera
  (`func_800D25E0`) isn't used, and the round 107 camera log was
  captured before the 3D started.
- Nearly all draws use z-compare; none uses primitive depth. So it isn't
  a backdrop depth tie.

The map-object drawer `func_800AF978` culls each static object in
`func_800AB980`: squared distance from the cull-record camera to the
object's footprint vs. the draw distance squared, then the view-cone
edge tests. The draw distance `0x8023A060`:
- is reset to 3400 / 2866 / 1800 by `func_8009AE38` at every scene start
- is then stepped +50 per game second (to a 5000 cap), or -50 under
  20 fps, by the frame-rate governor `func_80099FE8`

So during a shot it sits just past 3400, right where the background
buildings are. Small camera movements flip them across the cull distance,
and the steep fog band at the far plane gives the half-faded frames.

Fix (`src/game/cutscene_projection_fix.cpp`). On PC every frame is on
time, where the governor would always end at 5000:
- the scene-start store (`0x8009AF4C`) now writes 5000
- the governor's store (`0x8009A1F0`) never lowers it

The round 109 diagnostic stays for one more test, to confirm
`far_var=5000`.

## 2026-10-02, round 109: projection / depth diagnostic for the cutscene flicker

**Round 108 result:** no difference in the intro or credits. Either the
intro's projection isn't the one `func_800D25E0` builds, or the
flickering buildings are flat backdrop geometry tying with the cleared
depth (exact on hardware, unstable in floating point).

Temporary `[BTGA PROJ]` diagnostic (`src/game/projection_diag.cpp`, from
the per-VI scissor hook, every 2 s). It walks the frame display list and
prints:
- every projection matrix loaded (`G_MTX` with `G_MTX_PROJECTION`),
  decoded to m00/m11 and the depth terms m22/m23/m32/m33
- draw counts with z-compare, z-update and `G_ZS_PRIM`
- the `G_SETPRIMDEPTH` values
- the draw-distance variable

## 2026-10-02, round 108: cutscene camera's degenerate projection (far plane 0)

**Round 106 result:** no visible difference.

**Video analysis.** The user's 60 fps capture of the intro, split into
frames, shows the back-middle building:
- missing in irregular runs of 1-3 game frames
- occasionally half-faded

**Ruled out:**
- The frame-rate governor `func_80099FE8` pulls the far plane in by 50
  when fps drops under 20, or pushes it out by 50 (up to 5000), but only
  once a second.
- Cutscene scripts set the far plane only to fixed values (`0x800D289C`:
  the scene value from `0x803A66BE`; `0x800D28B0`: 5000).
- LOD selection (`func_800AE4D0`) uses fixed squared-distance thresholds
  (300 / 1000 / 1700).

**Round 107 diagnostic.** A per-frame `[BTGA CAM]` log during the intro
showed the gameplay camera and cull records unused (all zero), and the
draw-distance variable `0x8023A060` = **0** throughout.

**Cause.** The cutscene camera `func_800D25E0` calls `guPerspectiveF(37,
4:3, near 16, far = *(s32*)0x8023A060)`. The 4096 fallback is never
taken, because `func_800B0444()` always returns 1. Only `func_8009AE38`
(gameplay entry, from `func_8009C524`) initialises the variable (3400 /
2866 / 1800 for 1 / 2 / 3-4 players), so in the intro and credits it is
still 0.
- near 16 / far 0 is degenerate: `(n+f)/(n-f) = 1` and `2nf/(n-f) = 0`,
  so every vertex gets clip z == -w, exactly on the near plane.
- The RSP's fixed-point clip test is exact, so on hardware nothing is
  clipped (and nothing fogged).
- RT64 clips in floating point, so rounding lands distant triangles
  randomly on either side of the plane: the flicker.

**Fix** (`src/game/cutscene_projection_fix.cpp`): a hook before `mtc1
$v1, $f0` (`0x800D2AFC`) replaces a far plane <= near with 32767. That's
deliberately not the function's own 4096. The game's fog band is the
last 0.5% of the depth range (`G_MOVEWORD` fog `0x64009D00` in
`func_8007A250`), so at 4096 everything past about 2500 units would fog
out. With far 0 nothing was fogged, and at 32767 fog starts past about
5000 units. The round 107 diagnostic is removed.

## 2026-10-02, round 106: snap delta time in the intro/demo/credits update too

**Round 105 confirmed:**
- Cutscene sides are black at every HUD Ratio.
- Gameplay HUD and edges are fine; other cutscenes are fine.
- The one ground piece that pops in at level start only happens at one
  spot in level 1. Left as is.

Next report: distant objects flicker in and out rapidly in the intro movie
and the credits (the credits flicker reported back in rounds 86-89).

Findings:
- Ruled out a frame-time draw budget. The 64-bit value the render-side
  `osGetTime` users compare against (`0x80126E50`) is `osClockRate`
  (62.5 MHz), i.e. delta-time conversion, not a budget.
- The routine at `0x800BF618` (inside `func_800BF484`'s symbol, no
  references) is a dead copy of it.
- `0x80116840` is just the display-list and matrix double-buffer index.
- The cutscene camera (`func_800D25E0`) uses fovy 37, near 16 and a
  normal far plane, so depth precision isn't the cause either.
- **Found:** `func_800BFAEC` is the per-frame update for the non-gameplay
  modes (driven by `func_8009C524`, which also runs the cutscene box
  drawer). It computes delta time from `osGetTime` exactly like
  `func_800BF80C`, then stores it raw at `0x800BFC80`. So round 89's
  snapping never applied to the intro, attract demo or credits, the modes
  where stutter and flicker were always worst.

Fix: `btga_frame_dt` is also hooked before `0x800BFC80` (after the
`L_800BFC7C` join, so both its measured path and its fixed-value path
from `0x80219488` are covered).

## 2026-10-02, round 105: letterbox sides via the frame clear, independent of HUD Ratio

Round 104 results:
- The HUD is right at all three HUD Ratio settings, and menus are fine.
- With HUD Ratio **Expand** (and 16:9 on a 16:9 window), the cutscene
  sides are now black.
- At **Original** they still show sky. RT64 positions anchored origins by
  the HUD Ratio percentage, so at Original anchored bars (and their
  widened scissor) stay in 4:3 by design.

The letterbox shouldn't depend on a HUD setting, so it's now fixed at the
source.
- `func_8007A250` builds each frame's colour clear: `G_SETFILLCOLOR`
  (sky RGB from `0x801144F4`), then `G_FILLRECT` `0xF64FC3BC`, with its
  display-list head in the stack variable `0x24($fp)`.
- A hook right after that fill rect (`0x8007A5A4`) checks whether the
  previous frame was letterboxed. If so, it appends:
  - a black fill of the whole screen, which RT64 stretches to the window
  - the sky colour again over just the 3D view rectangle, which isn't
    full width, so RT64 maps it into the 4:3 area unchanged
- The view rectangle is derived from the bars `func_800D56FC`'s box
  drawer drew: left bar's right edge, right bar's left edge, top bar's
  bottom, bottom area's top. The box hooks now only track the bars; they
  no longer anchor them.

## 2026-10-02, round 104: widen the scissor for anchored draws; right-origin offset

Round 103 results:
- No crash.
- Pickup messages are good.
- With HUD Ratio at 16:9 or Expand, the map and ammo box are cut off or
  missing. At Original they're fine.
- The cutscene side areas are still sky-coloured. `[BTGA BAR]` showed
  `func_800D56FC`'s box path drawing the bars (x 286..320, players=1,
  scale 1.333), so the anchoring was being emitted.

Two RT64 behaviours (`rt64_framebuffer_renderer.cpp`, `rt64_rdp.cpp`)
explain both:
1. Every rect is clipped to the call's scissor. The scissor is converted
   with its own origins, so the game's 0..320 scissor (no origin) maps to
   the centred 4:3 area, and anything anchored past it is clipped. That
   cut off the bars' extensions and the HUD at the wider HUD ratios.
   While anything is anchored, `emit()` now sends `gEXPushScissor` +
   `gEXSetScissor(G_SC_NON_INTERLACE, LEFT, RIGHT, 0, 0, 0, 240)` (the
   whole window), and `gEXPopScissor` on reset. No HUD or box routine
   sets its own scissor, so a single push/pop around each element is
   safe.
2. `RDP::movedFromOrigin` adds the framebuffer width to right-anchored
   coordinates, so they must be given relative to the right edge.
   Right-anchored HUD elements and the right bar's right edge now get a
   -320*4 offset (as Zelda64Recomp's HUD does with -SCREEN_WIDTH*4).
   Before, the right-anchored ammo box was placed a screen width to the
   right.

Diagnostic removed.

## 2026-10-02, round 103: fix round 102's crash at level start; cutscene bar diagnostic

Round 102 results:
1. Title screen, logos and menus are fixed.
2. The cutscene side areas are still sky-coloured.
3. The game crashed right after picking a tank at level start.

**Crash.** `func_800C7C10` (the map) copies the caller's display-list
head to a stack local (`sp+0x18`), draws through it (`func_800C7650`
gets the same local), and writes it back at `0x800C81F8`. Its stack frame
is then popped before `jr $ra`. Round 102 recorded the pointer the last
texture rect wrote through (the local) and used it for the reset at the
map's exit hook, after the frame was gone, which corrupted the caller's
stack. Emission now records a separate *home* pointer for the reset: the
map's entry `a0`, or `0x803A5944` for interpreter elements and the
widgets and number drawers they call.

**Cutscene bars.** Neither the interpreter fill hook (round 101) nor the
`func_800D56FC` hook (round 102) changed them. The only other fill-rect
builder, the routine at `0x800BBE24` (merged into `func_800BBDC0`'s
symbol), has no references and looks dead. Temporary `[BTGA BAR]`
diagnostic: every 2 s each fill path prints its call count, last x
range, the player-count byte (`anchoring_active` requires <= 2) and the
widescreen scale.

## 2026-10-02, round 102: HUD anchoring limited to the gameplay HUD; cutscene bars via func_800D56FC

Round 101 test results:
1. Cutscene side areas still sky-coloured.
2. HUD mostly right, but should sit even closer to the edges; pickup
   messages partly cut off.
3. Parts of the main menu cut off.
4. One ground piece still pops in at level start.

New: the 3DO logo, the title screen and other static images were cut in
half. They're sprite strips drawn by the same interpreter, and round
101's per-sprite x rule anchored the left strips left and pushed the
right ones off-screen.

The script data explains the structure. The 1-player HUD script at
`0x8011DEF0` has 16-byte elements (opcode, colour, x, y, ...,
data/function pointer). It holds the health bar (op 16 at 129,216),
sprite frames (op 3/10 at 262), numbers (op 8), and op 23 widgets: the
kill counter `0x800C9A3C` at x 264, and `0x800C8484` at x 0. The map
(`func_800C7C10`) isn't an interpreter element at all; it's drawn
through an object table (`0x8011DDA0`, `func_800C8350`).

Changes (`src/game/widescreen.cpp`):
- At interpreter entry, a script counts as gameplay HUD only if it
  contains the kill-counter widget. Only HUD scripts are anchored, so
  title screens, logos and menus are left alone.
- Each HUD element is anchored by its own script x, at dispatch
  (`0x800BCC04`, element in `$fp`), and only for element types seen in
  the HUD (ops 3, 8, 10, 14, 16, 23). Text is never anchored, so strings
  aren't split.
- The map is anchored left for the whole of `func_800C7C10`.
- Anchored HUD elements move a further 16 px outward (rect offsets
  of ±64 in 10.2), since the original layout keeps a TV-safe margin.
- Round 101's interpreter fill hook didn't catch the cutscene bars, so
  they must come from `func_800D56FC`'s box drawer (FA + F6 written
  through its own display-list head `0x803A69E4`). The edge-bar rule is
  applied there too (hooks at `0x800D5B10` / `0x800D5BF0`).
- Resets now go back to the display-list head the alignment was emitted
  on.

## 2026-10-02, round 101: widescreen HUD anchoring and cutscene letterbox bars

The round 99b/100 logs settled both questions.

**Cutscene sides.** The intro frame draws:
- a sky-coloured fill-mode clear of 0..319 x 0..239 (RT64 snaps it to the
  scissor and stretches it, since it spans the full width)
- black 1-cycle bars: 0..34 x 0..134, 286..320 x 0..134, 34..286 x 0..19
- a black 0..320 x 134..240 area, which is also stretched

The side bars aren't full width, so they stay inside the 4:3 frame, and
the stretched sky shows beside them.

**HUD.** The call sites map onto the screenshot:
- `func_800C7C10`: the map (frame through `func_800C7650`, image at
  `0x800C7CA0`, marker at `0x800C7FFC`)
- `func_800C9A3C`: the kill counter
- interpreter sprite call `0x800BD3A8`: health frame, ammo box and weapon
  icon
- `0x800BD524`: the health fill
- numbers through `func_8009700C`, text through `func_80096F48`

All of it is drawn by `func_800BC9F4`, a 2D overlay script interpreter (a
jump table of 23 element types at `0x800731A0`), which also draws the
cutscene bars. Every element writes to the display-list head at
`0x803A5944`.

Fix (`src/game/widescreen.cpp` plus hooks in `func_800BC9F4` and
`func_8007C364`). In Expand, with 1-2 players, each element gets an RT64
`gEXEnable` + `gEXSetRectAlign` written at the display-list head, then a
reset after it:
- map widget: left; kill counter widget: right
- sprite and number elements: by x (left of 120 → left, from 200 →
  right, else centred), so the health bar stays centred and the counter
  under the map follows it. Text strings are never anchored, so centred
  cutscene text stays whole.
- fill rects: a bar touching the left or right edge gets only that edge
  anchored (letterbox bars reach the window edge); other HUD panels use
  the x rule

How far an anchored element moves follows the Graphics tab's HUD Ratio
(default Clamp 16:9). The round 99/100 diagnostics are removed.

## 2026-10-02, round 100: cutscene side areas in Expand (temporary diagnostic)

User screenshots:
- **Gameplay HUD in Expand** (all of it sits in the centred 4:3 area).
  Positions in game pixels:
  - map: x 31-101, y 134-207
  - "0" counter below it: x 89-94, y 211-222
  - weapon/ammo box: x 261-285, y 192-220
  - kill counter and icon: x 256-282, y 20-34
  - health bar: x 130-192, y 214-222

  Wanted:
  - anchored **left**: the map, and the "0" with it
  - anchored **right**: the ammo box and the kill counter
  - **centred**: the health bar
- **Letterboxed intro cutscene in Expand.** The areas left and right of
  the 4:3 image show the scene's sky/clear colour for game y ~0-133. The
  bottom (text area) is black across the whole window, and the 4:3
  borders around the 3D view are black. RT64 stretches a fill rect to
  the window edges when it spans the framebuffer pair's scissor width
  (`rt64_framebuffer_renderer.cpp`), so some full-width rect is being
  stretched, but the static DL doesn't show which.

Temporary diagnostic: `btga_dl_fill_diag` (in `src/game/hud_diag.cpp`,
called from `btga_fix_screen_edge_scissors` every VI, throttled to 2 s)
walks both gfx task display lists. It prints every `G_FILLRECT` in draw
order with its rect, cycle type, fill/prim colour and active scissor, as
`[BTGA FILL]`.

## 2026-10-02, round 99: HUD anchoring groundwork (temporary diagnostic)

Goal: in Expand, anchor the map and ammo HUD elements to the screen
corners and leave the health bar centred. RT64 does this with extended
GBI: `gEXEnable` (an F3DEX2 `G_SPNOOP` with RT64's magic number), then
`gEXSetRectAlign(left/right origin)` around the element's texture
rectangles. The Graphics tab's HUD Ratio setting then scales how far
toward the edges they move.

Findings so far:
- Every texture rectangle is built by `func_8007C364` (the only code
  that builds `G_TEXRECT`). It's called directly from `func_80096A54` and
  through the wrappers `func_8007C9B8` (26 callers), `func_8007CE64` and
  `func_8007D39C`.
- The frame display-list write pointer is the global `0x803A5944`, and
  the matrix allocator is `0x803A5930` (`func_800BC6EC`). Native code can
  append RT64 commands at `*0x803A5944`.
- `func_800BC6EC` (fovy 37, 4:3, own look-at) and the `func_800C7650`
  9-slice box drawer look like menu code, not the in-game HUD.
- Every HUD sprite position is computed at runtime, so a temporary
  diagnostic (`src/game/hud_diag.cpp`, entry hooks on the four functions
  above) prints each call site's sprite position range every 3 seconds
  as `[BTGA HUD] site=...`, to match call sites to the map and ammo.

Round 99b: the first log reported every site as `00000000`. Recompiled
code turns `jal` into a direct C call and never writes `$ra`, so an entry
hook can't see its caller. Each of the 36 `jal`s to these functions now
gets a hook that records its own address first, and the log also counts
distinct sprite pointers per site.

## 2026-10-02, round 98: widescreen (Expand) culling

**Round 97 confirmed:** the right/bottom strip is gone. With it fixed,
RT64's Expand mode now widens the 1-player 3D view on its own (user
confirmed: wider, not stretched). RT64 (`rt64_projection_processor.cpp`,
`G_EX_ASPECT_AUTO`) does this for any projection whose viewport and
scissor cover the full framebuffer-scissor width. The old 319-pixel
scissor had failed that test, which is why only the full-width clear
used to extend.

New report: in Expand, ground textures (and effects) near the new side
edges pop in and out. The game culls against its own 4:3 cone.
`func_800AC9E8` builds a per-player cull record each frame
(`0x802194B4`, stride 0x28): camera position, normalized ground-plane
direction, and that direction times a per-layout factor k from
camera+0x168. `func_800A72C0` sets k from `0x80072C8C...`: 2.29 for 1P,
1.12 for 2P halves, 2.2 for quadrants. These are about 1/tan of the half
horizontal FOV for fovy 37 at aspect 4:3 / 8:3. Consumers (e.g.
`func_800ACCB4`) test `forward > 0 && |k * lateral| < forward`.

Fix (`src/game/widescreen.cpp`): hooks right after both `lwc1 $f0,
0x168($s0)` loads in `func_800AC9E8` (`0x800ACBF0`, `0x800ACC04`) divide
k by the widen factor. That factor mirrors RT64's Expand target: window
aspect / (4/3), at least 1, and 1 in Original. `update_gfx` in
`main.cpp` computes it every frame. Only cameras whose viewport display
list spans the full width are widened (`0x01000138/150/168`); RT64
leaves quadrant views at 4:3.

## 2026-10-02, round 97: screen-edge scissor fix retargeted at the live display-list copy

**Round 95/96 confirmed:** Controller Pak saving works on the user's
machine. The right/bottom strip was still there.

Round 94 patched the viewport display lists where they sit in the loaded
image (`0x80127F68...`), but the game never draws from there. Nothing
references those addresses directly; the frame calls them through
segment 1 (`0x01000138`, `0x01000150`, ...). Segment 1's base comes from
`0x801144F0`, set at init (`0x80079F70`-`0x80079FD0`): the game DMAs the
0x400-byte block at ROM `0xB7E30` (the image's `0x80127E30`-`0x80128230`)
into a buffer at `0x803B17B0` and stores that address there. Round 94's
writes landed in the unused original.

`btga_fix_screen_edge_scissors` now reads the buffer address from
`0x801144F0` and patches the same six `G_SETSCISSOR` words at the same
offsets in the copy, still only while each holds its ROM value.

## 2026-10-02, round 96: fix round 95's crash on launch

Round 95's build closed immediately on launch (never reached Task
Manager). Reproduced in the sandbox: SIGSEGV in
`Config::get_option_value` from `btga::config::get_local_multiplayer()`
in `main()`. `game_config.cpp` kept a pointer to the `Config&` that
`create_general_tab()` returned, but recompui keeps the tabs in a
`std::vector` (`ui_config.cpp`, `configs.push_back`), and creating the
Graphics/Controls/Sound/Mods tabs afterwards reallocated it. The options
are now read through `recompui::config::get_general_config()` on every
call. After the fix the binary starts and idles at the launcher under Xvfb.

## 2026-10-02, round 95: cleanup of diagnostics; Controller Pak saves, rumble, multiplayer, audio fixes

**Cleanup (deferred since round 65).** Removed every temporary
diagnostic, keeping the fixes they led to:
- `src/game/vi_dispatch_diag.cpp` (the `[BTGA DEBUG v3]`, `[BTGA PACING]`
  and `[BTGA DL]` prints) deleted, along with its calls in
  `func_800A1858`'s RECOMP_PATCH and its two `syms.ld` entries.
- The round-52 `[BTGA DEBUG v2]` hook on `func_800988E8` removed from
  `battletanxga.us.rev0.toml`.
- `[BTGA DEBUG]` logging removed from `scheduler_workaround.cpp` and
  `[BTGA DT]` from `frame_dt_fix.cpp`; the yield and the dt snapping stay.
- `main.cpp`'s `checkpoint:` traces, "main() started" and "SDL Video
  Driver" prints removed; real errors and the terminate handler stay.

**Feature gaps found in an audit**, all now implemented:

1. **Saves.** The game has no cartridge save; it saves to a Controller
   Pak through libultra's osPfs* API, which stock librecomp
   (`librecomp/src/pak.cpp`) answers with "no pak". New
   `src/game/controller_pak_hle.cpp` defines all ten osPfs*_recomp
   functions (so the linker no longer pulls in `pak.cpp`) over a raw 32 KB
   `.mpk` image per controller: `saves/<game id>_pak1.mpk` (pak2..4 for the
   other ports). It uses the standard layout (ID area, mirrored inode
   table with checksum, 16-entry note table, 123 data pages), so files are
   interchangeable with Project64-style single-pak `.mpk` saves. The game
   allocates one 256-byte file per save, lists saves with osPfsFileState
   over all 16 slots, and treats error 5 as an empty slot. That flow was
   checked offline (allocate/exist/write/reload/read/state/free/delete),
   and the written image passes the ID and inode checksum rules.
2. **Rumble and pak choice.** On the N64 a controller holds one pak. The
   game probes each port with osPfsInitPak and calls osMotorInit only when
   that returns `PFS_ERR_ID_FATAL` (10) (`func_800985A0`,
   `func_80098CC8`). New General-tab options (`src/main/game_config.cpp`):
   *Player 1 Accessory* (default Controller Pak) and *Players 2-4
   Accessory* (default Rumble Pak). A Rumble Pak port answers 10 from the
   emulated pak, and the runtime's own osMotor* drives SDL rumble.
3. **Local multiplayer.** Ports 2-4 were hard-wired as unplugged. New
   *Local Multiplayer* option (applies on restart). It puts recompinput in
   multi-player mode and reports one connected port per assigned player
   (Controls → Assign players). In single-player mode only port 1 is
   connected, since every controller drives player 1 there.
4. **Audio.**
   - Stereo channels were reversed. Each stereo frame is one word-swapped
     RDRAM word, so the halves read back right-then-left (Zelda64Recomp
     swaps them the same way).
   - The Sound tab's volume was never applied.
   - The crackle came from underruns. The game sizes audio tasks from
     osAiGetLength, the runtime reserves only about 0.25 VI of headroom,
     and SDL drained in 1024-frame chunks. Now 2 VIs of headroom are
     reported, with a 512-frame device buffer.
   - Output is float. SDL resamples, because the device opens with no
     allowed changes; before, `SDL_AUDIO_ALLOW_FREQUENCY_CHANGE` could
     silently play the game's rate at the device's rate.

Builds in-sandbox; not yet run.

## 2026-10-02, round 94: right/bottom strip found -- the game's own off-by-one screen-edge scissor

The user then spotted the strip along the **bottom** edge too, a few
screen pixels thick. Round 93's `[BTGA DL]` log settled it: besides the
full-screen clear's `0..320 x 0..240`, every frame draws with scissor
**`0..319 x 0..239`**. Scissor lower-right corners are exclusive, so the
last column and row are never drawn. This is the classic
`SCREEN_WD-1, SCREEN_HT-1` off-by-one, hidden by TV overscan on hardware.
It explains everything: right *and* bottom, 1 framebuffer pixel (scales
with the window), clear colour in gameplay, stale in menus, and absent
from Bomberman Hero Recompiled on the same machine.

The scissors live in the game's static viewport display lists at
`0x80127F68...` (one per 1-3 player layout; the 4-player ones at
`0x8011CA00...` have deliberate margins). These are RDRAM data, so
`btga_fix_screen_edge_scissors` (`src/game/screen_edge_scissor_fix.cpp`,
called at the top of `func_800A1858`'s RECOMP_PATCH, `syms.ld`
`0x8F0000F4`) rewrites the six `G_SETSCISSOR` w1 words whose right or
bottom edge touches the screen border (319 -> 320, 239 -> 240). Each word
is written only while it still holds the original value (checked against
the ROM). Split-screen inner seams (x 159, y 119) are left as designed.

Builds in-sandbox; not yet run. The `[BTGA DL]` line should now show
`0..320 x 0..240` instead of `0..319 x 0..239`.

## 2026-10-02, round 93: audio works; investigating a stale strip at the right edge of the image

**Round 92 confirmed:** music and sound play and sound mostly right
(occasional slight crackle, expected with the plain `SDL_QueueAudio` push
in `main.cpp`). A crash after maxing every graphics option took about a
second to appear, consistent with GPU memory exhaustion from
resolution x downsampling x MSAA on an 8 GB card. Not treated as a bug.

New report: a thin strip at the right edge of the 4:3 image. In gameplay
it's the sky/clear colour; in menus it keeps "whatever colour it last
was". It's present at every resolution, scales with the window (a fixed
fraction of the width), and in Expand mode the whole side area shows the
same thing. Bomberman Hero Recompiled (same RT64) on the same machine
does not have it.

Ruled out so far:
- VI mode is libultra's standard NTSC LAF1 (`osViModeTable[3]`): width
  320, `xScale 0x200`, hStart/hEnd 108/748. RT64's `fbSize()` gives
  exactly 320x240.
- Game framebuffer is 320 wide (`gDPSetColorImage` width-1 `0x13F` at
  `0x8007A3DC`/`0x8007A494`). The full-screen scissor (`0xED000000
  005003C0`) and clear (`0xF64FC3BC`) cover 0..320 / 0..319 inclusive.
- Every static viewport (`0x80127E30` table for 1-4 player layouts) is
  full width.
- RT64 Original aspect mode doesn't widen (`aspectRatioScale` = 1.0);
  Expand intentionally extends full-screen fill rects, which is why the
  sides fill with clear colour there.
- The syms entry named `osViExtendVStart` (`0x800FBD88`) is a
  mislabeled one-line music-player setter, recompiled as normal code. It
  has nothing to do with the VI.

Since the clear reaches the strip in gameplay but the 3D scene and menu
backgrounds don't, something in the actual frames stops short. Added
`btga_debug_dl_extents` (`src/game/vi_dispatch_diag.cpp`, run from the
swap diagnostic every 2 s). It walks both gfx tasks' F3DEX2 display lists
(OSTask `data_ptr` at +0x30, following `G_DL`, segments via
`G_MOVEWORD`) and prints `[BTGA DL]` with the distinct color images,
scissors and viewports and the widest fill/texture rectangle. Builds;
not yet run.

## 2026-10-01, round 92: audio tasks run; the music sequencer's command handlers split at libmus's command table

Round 91's run got further: `[sp] Audio task: 801EC768` now alternates
with gfx tasks, so `M_AUDTASK`s are submitted and run through the
recompiled `n_aspMain`. Then `Failed to find function at 0x800FE1C4`,
inside the entry named `Ftron`. Round 83 predicted this: with audio live,
the libmus music sequencer runs, and its command handlers are reached
through a pointer table. The syms had several handlers merged per
named entry.

Found the libmus command table at `0x80126590`: 45 pointers, matching
libmus's 45 sequence commands. Every pointer that already landed on a
named entry agreed with libmus's command order (slot 0 `Fstop`, 3
`Fportoff`, 10 `Fviboff`, 18 `Fenvon`, 20 `Ftron`, 24 `Fwobbleoff`, 26
`Fveloff`, 29 `Fstereo`, 32 `Fprint`, 42 `Fchangefx`; slot 16
`Fenvelope` is round 84's recovered `func_800FAE70`). Split the 10
merged entries at the 32 table pointers that weren't function starts,
naming each piece by its libmus command. Every split point follows a
`jr $ra` + delay slot with no crossing branch. The two divide-guard
hooks keyed to `Fportoff` (`0x800fddb0`, `0x800fdf00`) moved to `Fdefa`
and `Ftempo`.

Verified in-sandbox: regenerated (1578 = 1546 + 32 functions, no
errors), hook/patch landings and switches identical, full build links.
Not yet run.

## 2026-10-01, round 91: the audio pipeline runs -- one microcode dispatch target was wrongly excluded

Round 90's first run aborted at game start with `Unhandled jump target
0x02B0 in microcode n_aspMain` (librecomp `rsp.cpp:57`, exit reason 3).
Command `0x0E` (`r26 = 0x0E011800`) dispatches through table slot 14,
`0x02B0`, which round 90 had dropped as "outside the text". But the RSP PC
is 12 bits, so it's IMEM `0x12B0`. Banjo's table holds the same value,
and RSPRecomp normalizes targets with `| 0x1000`. The code there is
`sh $t9, 0x4a($t8); j 0x10EC`, i.e. command `0x0E` enters the tail of the
handler at `0x12A8`. Added `0x12B0` to `n_aspMain.us.rev0.toml`.

The same log shows the pipeline round 90 enabled is alive: `[BTGA DEBUG
v3]` read `gate_0x801147E8=0x801ec768`, so the audio thread
(`func_80097844`) is posting real `M_AUDTASK` OSTasks and the
microcode was executing commands until it hit this one.

Verified in-sandbox: the build regenerates `rsp/n_aspMain.cpp` with
`case 0x12B0` and links. Not yet run.

## 2026-10-01, round 90: audio -- RSP audio microcode recompiled, audio library un-stubbed and its fragmented symbols merged

**Round 89 confirmed:** game speed is back to normal, motion is much
smoother, and the tank's rear logo decal no longer flickers. Moving on to
audio, which has been completely stubbed since rounds 57-58.

**RSP side.** Modeled on BanjoRecomp, which recompiles its `n_aspMain`
with N64Recomp's RSPRecomp. Ours came from the game's own audio-task
setup: `func_800FF698` passes ucode text `0x800FA210` and data
`0x801262E0`, and `0x800FA210 + 0xC60` ends exactly at round 84's
`func_800FAE70`. It's the same size as Banjo's `n_aspMain` but a
different build: our dispatch table (first 16 halfwords of the data)
holds Banjo's entries minus 4, with two empty slots and one `0x02B0`
(outside the text, an unused command). All 13 real targets follow a
`j 0x10EC` / `jr $ra`. New `n_aspMain.us.rev0.toml` (ROM offset
`0x8A210`, IMEM `0x04001080`). CMake now runs RSPRecomp to generate
`rsp/n_aspMain.cpp` (gitignored, ROM-derived, only when the ROM is
present, defining `BTGA_HAS_RSP_AUDIO`), and `get_rsp_microcode` returns
`n_aspMain` for `M_AUDTASK`. Graphics tasks stay on RT64's HLE.

**CPU side.** The n_ audio library (`0x800FFB30`-`0x80101C70`) was split
into fragments (`n_env_text_*`, `n_load_text_*`, `n_reverb_text_*`, ...)
that fall through or branch into each other. N64Recomp doesn't follow
fall-through, so each cut function returned early. That's the real
cause of the round 57/58 crashes in `n_alEnvmixerPull` / `_n_saveBuffer`
that the native stubs papered over. Merged them back into 17 whole
functions (35 fragments absorbed): adjacent pieces join while one falls
through into the next or any branch lands inside another piece; jumps to
another function's *start* stay tail calls. Every merged function ends
at its real `jr $ra`. No absorbed piece is called directly. The one
ROM-referenced piece, `0x801004F4`, is a case target in
`n_alEnvmixerPull`'s own jump table at `0x80077720`, which now resolves
(`jr $v0` at `0x80100120`, 9 targets, all inside the function).
`ignored` is now empty and `func_801000B0` is out of `stubs` (both
were fragments). Deleted `src/game/n_alEnvmixerPull_stub.cpp` and
`src/game/func_801025C0_stub.cpp`.

With `func_801025C0` real, `func_800FF698` should now build audio
command lists and call the table's `func_80097844`, which posts the
`M_AUDTASK` OSTask to `0x801147E8`; `func_800A140C` then submits it.
Round 66's spin fix in `func_80097844` becomes relevant again.

Verified in-sandbox: RSPRecomp generates `rsp/n_aspMain.cpp` from the
ROM; N64Recomp regenerates 1546 functions (1581 - 35) with no errors or
branch warnings and no remaining inter-fragment tail calls; hook/patch
landings identical; full build links. Not yet run -- expect the usual
crash-fix cycle now that audio code actually executes.

## 2026-10-01, round 89: correcting round 88 -- it fed the game double the delta time

Round 88's `[BTGA DT]` log showed both of its assumptions were wrong:

- The game's raw per-frame value is a steady **~0.75** (0.72-0.77), not
  1.0. That matches hardware: the game divides CPU-count ticks (46.875
  MHz) by the CPU clock rate (62.5 MHz), so a 30 fps frame is 0.75 and one
  VI is **0.375** units. The host-clock wobble is only about +/-3%.
- `btga_vi_tick` counted **3** per 30 fps frame (~90/s): `func_800A1858`
  runs off another message as well as VI. So round 88 substituted **1.5**
  where the game expects 0.75, making time-based motion run about 2x.
  The user's "helped in some places" can't be trusted.

Fixed: removed `btga_vi_tick` (patch call and `syms.ld` entry).
`btga_frame_dt` now snaps the game's own measured value to whole VIs
(`round(raw / 0.375) * 0.375`, steady state exactly 0.75), leaving
sub-VI values (first frame / zero) as measured. The `[BTGA DT]` line now
prints raw min/avg/max next to the value actually used.

Since the raw wobble is only +/-3%, delta time is probably *not* the main
cause of the visible stutter or the flicker (the tank's rear logo decal
flickering on its own, distant buildings flickering anywhere on screen).
Those look renderer-side and are the next thing to investigate.

Verified in-sandbox: regenerated (1581 functions, no errors), no
remaining `btga_vi_tick` references, full build links. Not yet run.

## 2026-10-01, round 88: frame-locked delta time -- the game times motion with the host clock

Round 87's pacing log ruled out presentation: steady state is exactly 30
fps (2 VIs and ~34 ms per swap, all 3 framebuffers in order, no repeats or
A->B->A). The only irregularities are occasional 100-270 ms hitches. None
of RT64's options (resolution, aspect ratio, MSAA) changed the remaining
stutter or the distant-building flicker, and the flicker can be anywhere
on screen. Thread priorities rule out the yield workarounds letting
lower-priority threads interleave: the main game thread
(`func_8009EEA0`) is priority 10, the lowest of the game's threads; the
VI dispatcher (`func_800A1290`) is 30.

Found it in the per-frame update `func_800BF80C`: it calls `osGetTime()`,
subtracts the previous frame's timestamp (`0x803A5938`), converts to us,
scales by `30.0 / 1000000.0` (constants at `0x80073290`/`0x80073294`), and
stores the result as a float at `0x803A5948`, the game's delta time in
1/30 s units (code like `func_800C68AC`/`func_800CFA84` multiplies by
it). On hardware the CPU reaches that point at the same phase of every
video frame, so it's a steady 1.0. Here `osGetTime()` is the host clock
and the main thread wakes at a slightly different moment each frame, so it
wobbles while presentation stays even, and objects step unevenly.

**Fix:** `btga_vi_tick` (called at the top of `func_800A1858`'s
RECOMP_PATCH, once per real VI, registered at `0x8F0000F4`) counts VIs.
A `[[patches.hook]]` on `func_800BF80C` right before `swc1 $f0,
0x5948($at)` (`0x800BFAC8`) calls `btga_frame_dt`
(`src/game/frame_dt_fix.cpp`). It replaces `$f0` with
VIs-since-last-frame * 0.5, falling back to the raw value on the first
frame or after a stall of more than 8 VIs (loads). A once-per-second
`[BTGA DT]` line reports the raw value's min/avg/max next to
VIs-per-frame, to confirm the wobble.

Verified in-sandbox: regenerated (1581 functions, no errors), hook lands
right before the store, `btga_vi_tick` lands at the top of the patch,
full build links. Not yet confirmed against a real run.

Separately reported: the logo decal on the back of the player's tank
flickers on its own. A coplanar decal flickering by itself is the
classic sign of depth fighting in the renderer's decal handling, a
separate issue from timing. Next, if it survives this round.

## 2026-10-01, round 87: menus confirmed; investigating remaining stutter with a frame-pacing diagnostic

**Round 86 confirmed:** the launcher and config menus now render text and
icons. Switching Graphics -> Framerate to `Original` reduced the
model stutter/flicker a lot (so RT64 interpolation was part of it), but
some remains, mostly in the credits. Distant buildings also sometimes
flicker or pop in and out.

Re-verified `patches/recompui_patches.c`'s `func_800A1858` against the
original disassembly: it matches instruction for instruction (threshold
check on `0x1F0`/`0x1EC`, `func_8007AF84(1)` = the `0xB4` "queued for
display" slot, one-shot unblank, swap, clear `0x1F0`). So frame
*selection* isn't the bug.

Added `btga_debug_swap_pacing` (`src/game/vi_dispatch_diag.cpp`, called
from the patch right before `osViSwapBuffer`, registered in
`patches/syms.ld` at `0x8F0000F0`). Once per second it prints `[BTGA
PACING]`: swaps, swap interval min/avg/max in ms, VIs per swap min/max,
repeats, A->B->A "back_and_forth" swaps, and distinct framebuffers seen.
That separates uneven swap timing (likely a side effect of the
cooperative-scheduler yield workarounds) from out-of-order presentation.
Builds in-sandbox; not yet run.

## 2026-10-01, round 86: launcher/config UI text and icons -- font family name mismatch, plus assets modeled on BanjoRecomp

**Round 85 confirmed:** Credits works. The user reports two remaining
issues. First, models stutter back and forth and sprites/textures
flicker, worst in the attract demo and credits and slight in gameplay.
Second, the recompui launcher and config menus show no text and broken
formatting (the user has been clicking blind).

Menu text: recompui's generated base stylesheet
(`lib/RecompFrontend/recompui/src/data/base_rcss.cpp`) sets `body {
font-family: "<registered family>" }`, and RmlUi names a loaded face by
the family name stored inside the font file. `main.cpp` registered
`LatoLatin-Regular.ttf` as `"Lato"`, but the file's internal family is
`LatoLatin` (read from its `name` table). So the stylesheet named a family
that was never loaded, and no text was drawn. Missing icons: recompui
loads 11 SVGs from `assets/icons/` (Caret, Cont, Keyboard, PlusKeyboard,
Question, Quit, RecordBorder, RecordSpinner, Reset, Trash, X), and none
existed here, leaving blank buttons and broken-looking layout.

Fix, modeled on BanjoRecomp (same RecompFrontend, same GPL-3 license as
this project): copied its `InterVariable.ttf` (OFL 1.1, notice in new
`assets/INTER_LICENSE.txt`), its 14 top-level `assets/icons/*.svg`, and
its `assets/promptfont/` (controller-glyph font with its own LICENSE).
`main.cpp` now registers `("InterVariable.ttf", "Inter Variable")`,
exactly as Banjo does. Banjo's own `recomp.rcss` is also a one-rule
placeholder (recompui generates the real styles in C++), so ours stays
as is. Assets resolve as `./assets/...` relative to the working
directory, so run the exe from the repo root as usual.

Builds in-sandbox; this sandbox has no GPU, so it can't render the UI.
Not yet confirmed against a real run.

On the stutter/flicker: the project's Framerate option defaults to
`Display`, i.e. RT64 interpolates up to the monitor's refresh rate, which
needs per-game matrix tagging this port doesn't have. That's the leading
suspect, and it needs the now-readable config menu to test
(Esc -> Graphics -> Framerate -> Original).

## 2026-10-01, round 85: three levels played; credits crash from a function entry starting one word early

**Round 84 confirmed on Windows:** the game played through to level 3
with no crashes. Back at the main menu, selecting Credits aborted with
`Failed to find function at 0x800F7650`. That's 4 bytes into
`func_800F764C`. Round 22 started that entry at `0x800F764C`, but that
word is a padding `nop` (after a data word at `0x800F7648`). The real
prologue (`addiu $sp, $sp, -0x30`) is at `0x800F7650`, and only that
address is referenced in the ROM. So the indirect call there found no
function start. Moved the entry to `func_800F7650` (`0x220`), leaving
the `nop` uncovered.

A scan for entries starting on padding found no other entry where the
start is unreferenced but the following prologue is. The other hits
are referenced at their own start, or are data in the `0x8011xxxx`
range.

Verified in-sandbox: regenerated (1581 functions, no errors), hook/patch
landings and switches identical, no references to the old name,
`func_800F7650` registered, full build links. Not yet confirmed against
a real run.

## 2026-10-01, round 84: mid-level crash in code the original syms never covered -- functions placed right after inline string data

Still in level 1, near where round 82's crash was, shooting / using
controls: `Failed to find function at 0x800DC214`. No syms entry covers
that address at all. It's inside a `0xCC0`-byte gap
(`0x800DB6E8`-`0x800DC3A8`) that the original symbol file left
uncovered, apparently because it starts with 8 bytes of data (`04000000
0000072e`). After that come four real functions, with clean jr-$ra
boundaries, no crossing or outgoing branches, and no `jal` callers (they
are reached only through pointers): `func_800DB6F0`, `func_800DB7A4`,
`func_800DB850` (its `jr $v0` at `0x800DBF04` resolves to a normal
3-case switch), and `func_800DC214`.

A scan of every uncovered gap in `.resident_first_mb` for `jr $ra`
found six more with the same pattern. Inline string or data comes first
(`TATE_PLAYING`, `ELLR`, `_FLAME_GANGL`, a few data words), then real
code the generator missed. Added, each validated (fully decodes, ends in
`jr $ra` + delay slot, no clean internal split, no branch leaving it
except to a known function start): `func_800866B0`, `func_800A7290`,
`func_800AA5D0`, `func_800DC7B0`, `func_800DC804`, `func_800F4D80`,
`func_800F4FF0`. The largest gap (`0x800F8DA4`-`0x800FAFBC`) is RSP
microcode and stays uncovered, except for the one CPU function at its
end, `func_800FAE70`, a pointer-referenced music-player handler. All
leading string/data bytes stay uncovered.

Verified in-sandbox: regenerated (1581 functions, no errors), hook/patch
landings identical, the only switch change is the new `0x800DBF04`
table, all 12 new functions registered, full build links. Not yet
confirmed against a real run.

## 2026-10-01, round 83: a full level played; level-complete crash in a mislabeled "osBbCardChange" entry

**Round 82 confirmed on Windows:** shooting works and a full level
plays through to completion. Right after the level was beaten, the game
aborted with `Failed to find function at 0x800CFA74`, inside the syms
entry named `osBbCardChange`. That's an iQue Player-only libultra name
that can't exist in this US ROM. The code is a run of small game
getters/setters (e.g. `0x800CFA74` is `lbu $v0, 0x65f8(0x803A0000); jr
$ra`), so the name is a mislabel like round 80's `__udiv_w_sdiv`.
Renamed to `func_800CFA50` (nothing else used the name). The batch tool
then split only this entry, into six pieces.

Verified in-sandbox: regenerated (1569 functions, no errors), hook/patch
landings and all switches identical, no references to the old name,
`func_800CFA74` registered, full build links. Not yet confirmed against
a real run.

Not done (yet): the batch tool still skips the 199 named entries that
N64Recomp recompiles normally. Some of these are known to be merged too,
e.g. the libmus music-command handlers (`Fstop`, `Fportoff`, `Fprint`,
...), which are dispatched through a pointer table. A full level played
without touching any of them, so with audio stubbed the sequencer
evidently isn't running them. Revisit once audio is implemented.

## 2026-10-01, round 82: in-game! Shooting crashed in an entry the batch tool couldn't decode

**Round 81 confirmed on Windows:** the options menu works and the game
reaches actual gameplay, playable for a few seconds. Firing aborted with
`Failed to find function at 0x800EE288`, inside `func_800EDF14`. It's a
clean boundary (real `jr $ra` at `0x800EE280`, prologue at `0x800EE288`,
no crossing branch), so why had round 78's batch missed it?
`tools/batch_split_merged_funcs.py` silently skipped any entry capstone
couldn't fully disassemble, and capstone ran in MIPS32 mode. String data
stored after a function's last return (here `66616b65`, "fake...") often
decodes as a 64-bit MIPS III op, which MIPS32 mode rejects. 15 `func_`
entries were affected.

Tool changes: disassemble in MIPS64 mode (the N64's R4300 is MIPS III),
and require every new piece to contain its own `jr $ra`, so a
ROM-referenced string after a return can never be split off as a
"function". Re-running added 5 functions across 4 entries and touched
nothing else: `func_800DD0D8` (+`func_800DD1C0`), `func_800EDF14`
(+`func_800EE288`), `func_800F7C30` (+`func_800F7D24`,
`func_800F7E64`), `func_800F8264` (+`func_800F85D8`). Of the other 11,
two are in `stubs` and the rest have no referenced clean boundary.

Verified in-sandbox: regenerated (1564 functions, no errors), hook/patch
landings and all switches identical, all 5 new functions registered,
full build links. Not yet confirmed against a real run.

## 2026-10-01, round 81: round 80 confirmed (full intro -> main menu); options-menu crash in the entry round 80 renamed

**Round 80 confirmed on Windows:** the attract demo plays all the way
through, and the game reaches the main menu. Changing options there
aborted with `Failed to find function at 0x800C0A64`, inside
`func_800C0704`. That's the entry round 80 moved and renamed from
`__udiv_w_sdiv`; round 78's batch had skipped it because it had a
library name. Re-running `tools/batch_split_merged_funcs.py` changed
only this entry. It splits nine ways, and both of its jump tables stay in
their own pieces (`jr 0x800C0774` -> `func_800C0704`, `jr 0x800C0914` ->
`func_800C08E0`). The crash address is a two-instruction "return 1"
function (`jr $ra; addiu $v0, $zero, 1`), most likely a menu callback.

Verified in-sandbox: regenerated (1559 functions, no errors), hook/patch
landings and all switches identical, `func_800C0A64` registered, full
build links. Not yet confirmed against a real run.

## 2026-10-01, round 80: demo crash was a function cut off mid-epilogue -- round 22's splits were chasing branches decoded from string data

Round 79 confirmed: the attract demo now plays until a nuke goes off and
its animation runs, then crashes with an access violation (no `Failed to
find function`). Debugger: `func_800DE52C` at `lhu $a2, 0x18($s2)`
(`0x800DE66C`), right after returning from `func_800DA4F0`. The same load
from the same `$s2` had succeeded just before that call, so the callee
was corrupting a callee-saved register.

`func_800DA4F0`'s syms entry (`0x140`) ended at `0x800DA630`, mid-way
through its own epilogue. The rest (`lw $s7..$s0`, `addiu $sp, 0x78`,
`jr $ra`) was a separate entry, `func_800DA630`. **N64Recomp never emits
a fall-through call into the next entry**, so a function cut short just
returns early. Here that meant it never restored `$s0`-`$s7` and never
popped its frame, corrupting every caller.

Round 22 made that cut on purpose, along with one at `0x800DB258`,
because `func_800C48F0` appeared to branch to both addresses. It
doesn't: the 8 bytes at `0x800C6918` are `10 54 52 4F 57 4D 4F 44`
(string data, "TROWMOD"), which disassemble as a `beq`/`bnel` pair. A
whole-table scan for entries that end without `jr`/`j` turned up one
more case of the same mistake and one off-by-8 boundary:

- `func_800C68AC` (round 78's tail piece of `func_800C48F0`): now ends
  at `0x800C6918`, leaving the 8 string bytes uncovered.
- `func_800DA4F0`: restored to its full `0x16c`; `func_800DA630` removed.
- `func_800DB1B0` + `func_800DB258` + `func_800DB4C8` (the last was the
  original syms' entry for that function's epilogue): merged back into
  one `0x338` function ending at its real `jr $ra`.
- `func_80086034`: ends at `0x8008615C`. The word there is "REMA"
  (`52 45 4D 41`), decoded as a fake `beql` into `0x80099664`.
- `func_80099534` + `func_80099664` + `func_80099690`: merged back into
  one `0x190` function. Same three-way cut, same cause.
- `func_800C0608` (`+8`) / `__udiv_w_sdiv`: the latter started 8 bytes
  early, on `func_800C0608`'s own shared `jr $ra; move $v0, $zero` exit.
  All seven `j`s to `0x800C06FC` come from inside `func_800C0608`, and
  its fall-through path returned without zeroing `$v0`. The real next
  function starts at `0x800C0704` (referenced twice as a ROM data word),
  renamed `func_800C0704`; nothing about it resembles libgcc's
  `__udiv_w_sdiv`.

The rest of that scan's game-code hits are benign: the boot entry, the
runtime-replaced exception handler, and trailing padding or data before a
real prologue. The audio-library (`n_*`) fall-throughs are left for when
audio is implemented.

Verified in-sandbox with the submodule's N64Recomp: 1551 functions
(1556 - 5 merged away), no errors; every fixed function ends in its real
`jr $ra` with no branch leaving its range; no references remain to the
removed names; hook/patch landings and all switches identical to before;
full build links. Not yet confirmed against a real run.

## 2026-10-01, round 79: round 78's batch confirmed -- the attract demo plays; one skipped entry fixed

**Round 78 confirmed on Windows:** idling at the title now plays the
intro/attract demo movie, new territory for this port. It crashed after
a while with `Failed to find function at 0x800ED804`, inside
`func_800ED4F4`, one of the two entries round 78 skipped as having an
"unresolved jump table".

Why it was skipped: the range ends with a stray `jr $zero` at
`0x800ED98C`, after the last real `jr $ra`. It's dead code that N64Recomp
emits as `LOOKUP_FUNC(0)`, not a jump table. The range's two real tables
(`jr $v0` at `0x800ED6C0` and `0x800ED87C`) were both resolved.
`tools/batch_split_merged_funcs.py` now ignores `jr $zero` when looking
for unresolved tables. Re-running it changed only this entry (round 78's
splits came out identical, and `func_80082A90` has no referenced
boundaries): `0x148` + `0x1c8` + `0x18c`. Each jump table stays in its
own piece, and the divide-guard hook at `0x800ed648` was re-pointed to
`func_800ED63C`.

Verified in-sandbox: regenerated (1556 functions, no errors), hook/patch
landings and all switches identical to before, both new pieces
registered, full build links. Not yet confirmed against a real run.

## 2026-10-01, round 78: batch split of every ROM-referenced merged-function boundary (one revertible commit)

Rounds 70-77 fixed eight `Failed to find function at 0x...` crashes one
at a time, each a merged-function boundary. Round 77's evidence (the
ROM-reference filter flagged all 8; any split with no crossing branch and
no jump-table target past it is semantically safe) justified doing the
rest in one pass. `tools/batch_split_merged_funcs.py` does it:

- Only unnamed `func_XXXXXXXX` entries, excluding the toml's `stubs` and
  `ignored` lists. Named library code (libmus `F*` handlers,
  `__udiv_w_sdiv`, `osBbCardChange`, ...) is left alone.
- Only boundaries right after a `jr $ra` + delay slot, with no
  branch/jump crossing them, whose start address is referenced in the
  ROM (literal word or `lui`/`addiu|ori` constant).
- Every resolved jump table (read from the generated `switch` statements)
  keeps its `jr` and all case targets in one piece. Entries containing an
  unresolved register jump are skipped entirely: `func_80082A90`,
  `func_800ED4F4`.
- All-zero (padding) pieces are not split off.
- Every `[[patches.hook]]`/`[[patches.instruction]]` whose address lands
  in a new piece is re-pointed to it. That was 15 hooks, all divide guards
  or yields, e.g. `func_800D6E40`'s six now live in `func_800D6EEC` and
  `func_800D7638`.

Result: 78 entries split into 203 new functions (1351 -> 1554). Verified
in-sandbox with the submodule's N64Recomp: no errors; the landing of all
180 hooks/instruction patches (by vram) is byte-for-byte identical to
before; all 186 jump tables are still emitted unchanged; and a full
build links, with the extra generated `funcs_N.c` files picked up via
round 74's `CONFIGURE_DEPENDS`. Not yet confirmed against a real run.
**If anything that worked before round 78 regresses, `git revert` this
one commit first.**

## 2026-10-01, round 77: three-way split of func_800F7EC0, and evidence on batching

Round 76 confirmed. Next idle-at-title crash: `Failed to find function
at 0x800F7F6C`, inside `func_800F7EC0`'s declared `0x1dc` range. Two
clean internal boundaries, no crossing branch, no jump table, no hooks.
`0x800F7F6C` is a 6-instruction leaf with no stack frame
(`lbu $v0, 0x21($a0)` ... `sw $v0, ($a1)`, `jr $ra`). Split `0xac` +
`0x18` + `0x118`. Verified in-sandbox (1351 functions, no errors, both
new pieces registered, full build links).

Evidence on pre-emptive batching: every merged-boundary crash so far
(`0x800CDAAC`, `0x800CCA6C`, `0x80092748`, `0x800D97EC`, `0x800DD82C`,
`0x800DEB1C`, `0x800EA224`, `0x800F7F6C`) is referenced in the ROM,
either as a literal data word or as a `lui`/`addiu` constant, so that
filter has 8/8 recall. Round 75's extra "starts with a stack-frame
prologue" filter would have *missed* this one (a frameless leaf), so
that refinement is wrong. Separately, a split at a boundary with no
crossing branch and no jump-table target past it is semantically safe
whether or not the piece is a real function: the code after it is
unreachable from the code before it.

## 2026-10-01, round 76: eight-way split of func_800EA14C, plus re-pointing a hook it displaced

Round 75 confirmed. Next idle-at-title crash: `Failed to find function
at 0x800EA224`, inside `func_800EA14C`'s declared `0xae0` range. Seven
clean internal boundaries, no crossing branch. Four jump tables, each
entirely inside its own piece (`jr 0x800EA274` -> `func_800EA224`, `jr
0x800EA7E0` -> `func_800EA714`, `jr 0x800EA914` -> `func_800EA8F4`, `jr
0x800EAAFC` -> `func_800EAA7C`). Split `0xd8` + `0x4f0` + `0x1e0` +
`0x70` + `0x5c` + `0xa8` + `0x14` + `0x1b0`.

New wrinkle: `battletanxga.us.rev0.toml` had a divide-by-zero guard hook
keyed to `func = "func_800EA14C"` at `before_vram = 0x800ea290`, and
that address now belongs to `func_800EA224`. Hooks are looked up by
function name, so it was re-pointed to `func_800EA224`. The hook text
only touches `lo`/`hi` and the registers it divides, so it doesn't
depend on which function it sits in. **Any future split needs this
check:** every `[[patches.hook]]` keyed to the function being split,
with a `before_vram` that falls into a new piece, must move to that
piece's name.

Verified in-sandbox with the submodule's N64Recomp (1349 functions, no
errors). Each switch and the divide guard are emitted in their expected
new functions, and a full build links. Not yet confirmed against a real
run.

## 2026-10-01, round 75: round 73 confirmed; five-way split of func_800DE930

With round 74's build fix, round 73 actually ran and worked: the next
idle-at-title crash moved to `0x800DEB1C`, inside `func_800DE930`'s
declared `0x47c` range. Four clean internal boundaries, no crossing
branch, no jump table, no hooks in range. `0x800DEB1C` opens with a
normal prologue (`addiu $sp, $sp, -0x60`). The three small pieces are
tiny leaf functions (e.g. `andi`/`sltiu`/`jr $ra` flag checks). Split
`0x164` + `0x2c` + `0x38` + `0x24` + `0x290`.

Verified in-sandbox with the submodule's N64Recomp (1342 functions, no
errors, all five pieces plus `func_8009F02C` registered) and a full
build that links. Not yet confirmed against a real run.

`0x800DEB1C` was on round 73's "ROM-referenced split piece" list, so
that filter does catch real ones. Adding "the piece starts with an
`addiu $sp, $sp, -N` prologue" narrows it to 128 pieces in 70 entries,
55 of them in ranges with jump tables. That might be batchable with
automated jump-table and hook checks, but each wrong split would break
currently-working code, so it isn't applied yet.

## 2026-10-01, round 74: round 73 never actually ran -- a new generated file wasn't being compiled, so every build since failed to link

Round 73's retest crashed at the same `0x800DD82C` it fixed. The source
and generated files on Windows were both correct, but the exe was older
than the regenerated `recomp_overlays.inl`, and `cmake --build` was
failing at link: `lld-link: error: undefined symbol: func_8009F02C`,
referenced from `register_overlays.cpp`'s overlay table. Each run since
had been the stale pre-round-73 exe.

Cause: the extra functions from rounds 70-73's splits pushed N64Recomp's
output into a new file, `RecompiledFuncs/funcs_24.c`. N64Recomp writes
`manual_funcs` (round 54's `func_8009F02C`) after all regular functions,
so it landed in that new file. `CMakeLists.txt` collected
`RecompiledFuncs/*.c` with a plain `file(GLOB)`, which only runs at
configure time, so `funcs_24.c` was never compiled into
`RecompiledFuncs.lib`. **Fix:** added `CONFIGURE_DEPENDS` to both
`RecompiledFuncs` globs, so every build re-checks for new generated
files (same as the `src/game/*.cpp` glob already did).

**Sandbox verification gap, also fixed:** this sandbox had been
regenerating with a stale `build/N64Recomp` binary that silently drops
`manual_funcs` entirely (no `func_8009F02C` anywhere in its output), so
its builds never referenced the symbol and never hit this. The
submodule's own `lib/N64ModernRuntime/N64Recomp/build/N64Recomp`
matches the Windows behaviour (1338 functions, `func_8009F02C` in
`funcs_24.c` and in `recomp_overlays.inl`). Use that binary for
in-sandbox verification from now on. Rebuilt with it: `funcs_24.c` is
picked up and compiled with no manual reconfigure, and
`func_8009F02C` is defined in `libRecompiledFuncs.a`. The link succeeds.

## 2026-10-01, round 73: four-way split of func_800DD75C (title-screen idle again)

Idle at the title again: `Failed to find function at 0x800DD82C`,
inside `func_800DD75C`'s declared `0xc18` range. The jr-$ra scan found
three clean internal boundaries. The range has two jump tables, and each
stays entirely inside its own piece: `jr` at `0x800DD878` targets
`0x800DD880`-`0x800DDCAC` (all in `func_800DD82C`), and `jr` at
`0x800DDFD8` targets `0x800DDFE0`-`0x800DE1D8` (all in `func_800DDF04`).
No hooks or instruction patches touch the range. Split `0xd0` + `0x6d8` +
`0x3f8` + `0x78`.

Verified in-sandbox: regenerated (1337 functions, no errors), all three
new functions are registered in `recomp_overlays.inl`, each switch is
emitted in its expected new function, and a full build succeeded. Not
yet confirmed against a real run.

Tried to get ahead of these with a pre-emptive filter: keep only split
pieces whose start address appears in the ROM as a literal word or a
`lui`/`addiu` pair, i.e. something a function pointer could hold. It
still flagged 261 pieces, many of them tiny fragments matching random
data words or targets of jump tables N64Recomp never resolved. That's
not reliable enough to bulk-apply, so these stay one-at-a-time.

## 2026-10-01, round 72: one more merged-function boundary from idling at the title screen

Idle at the title again: `Failed to find function at 0x800D97EC`,
inside `func_800D942C`'s declared `0x4d4` range. One internal `jr $ra`
(`0x800D97E4`), no crossing branch, no jump table, and `0x800D97EC`
opens with a normal prologue (`addiu $sp, $sp, -0x828`). The existing
`[[patches.hook]]` on `func_800D942C` (`before_vram = 0x800d9508`) stays
in the first piece and still lands after regeneration. Split `0x3c0` +
`0x114`.

Verified in-sandbox: regenerated (1334 functions, no errors),
`func_800D97EC` is registered in `recomp_overlays.inl`, and a full build
succeeded. Not yet confirmed against a real run.

## 2026-10-01, round 71: another merged-function boundary, hit by idling at the title screen

Left idle at the title screen with no input (likely the attract/demo
mode kicking in), the game aborted with `Failed to find function at
0x80092748`. That address was inside `func_80091768`'s declared `0x1234`
range. The jr-$ra boundary scan found two internal boundaries
(`0x80092748`, `0x8009277C`), with no branch crossing either. This range
also contains a jump table (`jr` at `0x80092050`); its 15 cases resolve
to `0x80092058`-`0x800920C4`, all inside the first piece, so the split
can't cut a table target off. Split three ways: `0xfe0` + `0x34` +
`0x220` = `0x1234`.

Verified in-sandbox: regenerated (1333 functions, no errors), both new
functions are registered in `recomp_overlays.inl`, and a full build
succeeded. Not yet confirmed against a real run.

A whole-table scan with the same method flags 362 of 1333 entries with
some internal clean boundary, but that count is inflated. Many are real
library functions (`ldiv`, `osYieldThread`, `_Litob`, ...) whose
"second piece" is just alignment-padding `nop`s after the return, and
47 of the 362 contain jump tables that would each need the target check
above. Bulk-splitting isn't safe without filtering those out first, so
these stay one-at-a-time as crashes surface them.

## 2026-10-01, round 70: round 69 worked -- the game renders and the menus play; next crash is another merged-function boundary at the Controller Pak check

**Round 69 confirmed on Windows:** the game runs, renders, and plays
through its menus, the first time it's gotten past boot. `[sp]
osSpTaskStartGo` alternates between the two gfx task buffers
(`0x801293E0`/`0x80129428`) indefinitely, and the throttled diagnostics
keep printing. No audio, as expected (round 58's DSP stub).

It then crashed at the menu step that checks for a Controller Pak:
`Failed to find function at 0x800CCA6C` / `overlays.cpp:368` -- the same
failure as round 64. `0x800CCA6C` sat inside `func_800CC574`'s declared
`0x950` range. A jr-$ra boundary scan of that range (capstone, same
method as rounds 56/59/64) found exactly one internal `jr $ra`
(`0x800CCA64`, delay slot `0x800CCA68`), and no branch crosses it.
`0x800CCA6C` opens with a normal prologue (`addiu $sp, $sp, -0x48; sw
$ra, 0x40($sp)`). Split into `func_800CC574` (`0x4f8`) and
`func_800CCA6C` (`0x458`), sizes summing to `0x950`.

Verified in-sandbox: regenerated (1331 functions, up from 1330, no
errors), `func_800CCA6C` is emitted (`RecompiledFuncs/funcs_13.c`) and
registered in `recomp_overlays.inl`, and a full `ninja
BattleTanxGARecompiled` build succeeded. Not yet confirmed against a
real run.

## 2026-10-01, round 69: the real post-3-frames freeze is func_8007A818's framebuffer wait; rounds 67-68 were wrong and are reverted

Round 68 stopped the crash but the freeze was back, identical to before:
3 gfx tasks, then nothing. A filtered run log showed *every* throttled
once-per-second diagnostic (`[BTGA DEBUG]` from all four yield hooks,
`[BTGA DEBUG v3]` from the VI-dispatch thread) printed exactly once in
a 20-second run -- the whole cooperative scheduler had stalled, not just
one chain. A Break-All debugger sample put the game thread
(`func_8009EEA0 -> func_8009D3A4 -> func_8007A0A0 -> func_8007A818`) at
`RecompiledFuncs/funcs_0.c:6257`.

`func_8007A818` acquires a free framebuffer for the next frame: three
framebuffers (indices 0-2), three "in use" slots at `0xB2/0xB4/0xB6` of
the state struct at `*0x80114500`, result stored to `0xB0`. If all three
are taken, it retries forever (`L_8007A880` -> `beq $v0, $a3,
L_8007A828`) with no OS call -- so ultramodern never switches threads,
the VI-dispatch thread (`func_800A1290` -> `func_800A140C` ->
`func_800A1858`'s `osViSwapBuffer`, which is what frees a framebuffer)
never runs, and its VI messages never even get drained from
`external_messages`. 3 framebuffers == exactly 3 gfx tasks. This is the
same unyielding-poll-loop family as rounds 50/51/53/60 -- and this game
thread is the one earlier rounds kept describing as "varying lines, never
stuck": it was varying lines *inside this loop*. Round 65's yield at
`func_8009D3A4`'s loop-back label never helped because that label is
only reached after `func_8007A818` returns.

**Fix** (`battletanxga.us.rev0.toml`, two hooks on `func_8007A818`):
- `before_vram = 0x8007A888` (the retry branch): yield via
  `btga_yield_via_priority_drop` only when no free buffer was found
  (`ctx->r2 == ctx->r7`, i.e. -1). The loop re-reads `0xB2/0xB4/0xB6`
  every pass, so a yield is sufficient.
- `before_vram = 0x8007A828` (entry wait): `lh $t0, 0xB0` is loaded once
  and `bne $t0, $a3` spins on the stale register -- the round 66
  pattern. Not the observed hang, fixed preemptively: only acts when
  `t0 != -1` (where the original would hang forever), yielding and
  re-reading `0xB0`. A no-op on the retry path, where `t0` is already -1.

**Correction to rounds 67-68 (reverted):** `0x801147E8` is not a gfx
gate and its value is not a throwaway sentinel. It's the pending-audio
`OSTask*` handoff slot: `func_80097844` builds an `M_AUDTASK` OSTask on
its own stack (type field `2` at `sp+0x10`, ucode pointers, sizes) and
posts that address there, then blocks on mq `0x801B4590`;
`func_800A140C` stores it into its `0x200` slot, preempts any running
gfx task with `osSpTaskYield`, and submits it; `func_800976AC` wakes the
audio thread and clears the slot once it's done. With audio stubbed
(round 58), the slot correctly stays 0 -- "no audio task pending". Round
67's `1` "sentinel" got submitted to the SP as a task pointer -- its
crash log literally shows `osSpTaskStartGo(0x00000001)` -- and round 68's
hook would have done the same the first time `func_800976AC` ran. Removed
the `func_800976AC` hook and `src/game/gfx_gate_workaround.cpp`. Round
66's `func_80097844` spin fix stays (correct on its own; unreachable
while audio is stubbed).

Verified in-sandbox: regenerated (1330 functions, no errors), confirmed
both hooks land at `L_8007A828` and right before the `0x8007A888` branch,
no remaining `btga_reopen_gfx_gate` references, and a full `ninja
BattleTanxGARecompiled` build succeeded. `patches.elf` is unchanged from
round 68. Not yet confirmed against a real run -- if this works,
`[BTGA DEBUG]` should now print every second (the retry path calls
`btga_yield_via_priority_drop`, which carries that diagnostic) and
`[sp] osSpTaskStartGo` should keep appearing past 3.

## 2026-10-01, round 68: round 67's fix made the game crash instead of freeze -- reopening the gate every VI tick raced ahead of the SP; retargeted to fire only when the real code clears it

Tested round 67's fix on Windows: the game now runs for a moment (black
window, a handful of ticks of normal startup output) then crashes with an
access violation (`0xc0000005`) instead of freezing. Progress -- the
freeze is gone -- but a new, faster-onset bug replaced it.

Root cause: `btga_reopen_gfx_gate` was called unconditionally from
`func_800A1858`'s RECOMP_PATCH, which fires every real VI tick (~60/sec).
That reopened `0x801147E8` far more often than the real game ever would
have, letting `func_800A140C` build and submit new SP tasks every tick
with none of the backpressure the two-slot pending-task state
(`0x200`/`0x204`, managed by `func_800A15F0`) is designed around --
submitting a new task before the SP had drained the previous ones
corrupts that state, crashing the process almost immediately (only a
single `[sp] osSpTaskStartGo` print before the crash, versus 3 before
round 67).

**Fix:** moved the hook to fire only when the real game actually clears
the flag. `func_800976AC` is the *only* place that ever clears
`0x801147E8` (its one call site is `func_800A15F0`'s own "both task slots
empty" path, `RecompiledFuncs/funcs_8.c:789`) -- i.e. real SP task
completion, which is the correct, naturally-rate-limited pacing signal
for this flag (whatever cadence the SP actually drains tasks at), unlike
a fixed VI-tick timer. `battletanxga.us.rev0.toml` now hooks
`func_800976AC` at `before_vram = 0x800976D0`, immediately after its real
clear (`sw $zero, 0x47E8($at)` at `0x800976CC`), calling
`btga_reopen_gfx_gate` right there -- so the gate reopens at exactly the
same rate the game's own code already decided it was safe to clear it,
instead of racing ahead of the SP. Removed the call from
`patches/recompui_patches.c` and the now-unused `patches/syms.ld` dummy
symbol entry (no longer routed through the ELF patches pipeline at all --
this is a plain `[[patches.hook]]` text splice like the other native
hooks in this file).

Verified in-sandbox: rebuilt `patches.elf` back to its pre-round-67 state
(the reopen call no longer lives there), regenerated via `./build/N64Recomp
patches.toml` then `./build/N64Recomp battletanxga.us.rev0.toml` (no
errors), confirmed `btga_reopen_gfx_gate(rdram, ctx);` now lands only in
`RecompiledFuncs/funcs_5.c` right after `func_800976AC`'s clear (and no
longer in `RecompiledPatches/patches.c`), and a full `cmake ..  && ninja
BattleTanxGARecompiled` build succeeded end-to-end. Not yet confirmed
against a real run.

## 2026-10-01, round 67: found and fixed the real cause of the permanent post-3-frames freeze -- the gfx-task gate (0x801147E8) never reopens because round 58's audio-DSP stub starves its only re-opener

Round 66's fix made no observable difference. Rather than guess again,
added two targeted entry-hook diagnostics (now removed, having served
their purpose): `func_800A15F0` (the "submit pending gfx task, clear the
gate once empty" driver, found via `func_800A1290`'s dispatch table) is
confirmed to run **exactly 3 times then never again**; `func_80097844`
(the only other writer of `0x801147E8`, round 66's fix target) is
confirmed to be **called zero times in a real run**. Since
`func_80097844` is reached exclusively through a 3-entry function-pointer
table (`0x801147EC/F0/F4`, registered once at boot by `func_80097560` ->
`func_800FBDBC` into global `0x8012686C`, confirmed via a raw ROM binary
search for its address since it has no other textual reference anywhere
in `RecompiledFuncs/*.c`), traced every reader of that table.

`func_800FF698` (`RecompiledFuncs/funcs_19.c`) is the audio-processing
loop that reads it: it calls table offset 0 once, then loops calling
offset 4 while `osAiGetLength() & 0x80000000`, and -- the key find --
calls table offset 8 (`func_80097844`) at `funcs_19.c:1440-1445`, but
*only* when a local "did we build any audio commands this pass" flag
(an output param at `$sp+0x20`) is non-zero. That flag is written by
`func_801025C0` (`$a1` out-param, read back right after the call at
`funcs_19.c:1414-1416`) -- which is **round 58's hand-written stub**
(`src/game/func_801025C0_stub.cpp`), chosen back then to unconditionally
write 0 there and short-circuit a real crash deeper in unimplemented
audio-DSP internals (`n_alEnvmixerPull` / `_n_saveBuffer`). That stub was
the right call to avoid the crash, but it has a side effect nobody
connected until now: it permanently starves `func_800FF698`'s only call
site for `func_80097844`, so the gate it would reopen never does.

**Why not just call `func_80097844` directly instead?** Its real argument
is a pointer the caller dereferences at offsets `0x0/0x4/0x8/0xC` before
any gating check runs (`funcs_5.c:5265-5278`) -- in the real call site
it's `&sp[0x10]` from `func_800FF698`'s own frame, which we have no
native equivalent of; calling it with a null or fabricated pointer risks
an out-of-bounds read. But the value it stores into `0x801147E8` on
success (`funcs_5.c:5342` / `:5357-5358`) is just `sp + 0x10` from *its
own* frame -- a transient address that's never dereferenced by any reader
(`func_80097660` only returns it raw, `func_800A140C` only tests it for
non-zero) -- i.e. a non-null sentinel, not real data. Reopening the gate
only needs *some* non-zero value there.

**Fix** (`src/game/gfx_gate_workaround.cpp`, wired into
`patches/recompui_patches.c`'s `func_800A1858` RECOMP_PATCH, same safe
per-VI-tick call boundary as the existing live diagnostic):
`btga_reopen_gfx_gate` checks `0x801147E8` every real VI tick and writes
a `1` sentinel whenever it's found cleared. Runs *after*
`func_800A140C`'s own gate-check for the current tick (it's called from
inside that function, near its end), so it only ever affects the next
tick, never races the current one.

Also removed round 66 parts 3-4's investigative entry-hook diagnostics
(`btga_debug_800A15F0_entry`, `btga_debug_80097844_entry`, and their
`[[patches.hook]]` entries) now that they've served their purpose --
kept the live `gate_0x801147E8` read in `btga_debug_vi_dispatch_live`
since it directly covers verifying this fix (should stop reading 0 once
the gate takes hold), and kept round 66's actual spin-fix (now mostly
moot since this path isn't reached in practice, but still correct in
isolation if it ever is).

Verified in-sandbox: rebuilt `patches.elf` (`cd patches && make
CC=clang LD=ld.lld` -- this sandbox's `make`/`cc` defaults silently
resolve to plain `cc`/`ld`, not `clang`/`ld.lld`, so both must be passed
explicitly here), added the new native symbol to `patches/syms.ld`
(`btga_reopen_gfx_gate = 0x8F0000F0`, next free dummy slot after
`btga_debug_vi_dispatch_live`), regenerated via `./build/N64Recomp
patches.toml` then `./build/N64Recomp battletanxga.us.rev0.toml` (1330
game functions, 60 patch functions, no errors either time), confirmed
`btga_reopen_gfx_gate(rdram, ctx);` lands in
`RecompiledPatches/patches.c`, and a full `cmake .. && ninja
BattleTanxGARecompiled` build succeeded end-to-end including linking.
Not yet confirmed against a real run -- next step is the user pulling,
regenerating, and rebuilding on Windows to see whether the screen keeps
updating past the 3-frame mark.

## 2026-10-01, round 66: round 65's whole investigation was a red herring -- the real deadlock was a fifth unyielding-poll-loop, structurally different from the first four

Round 65 parts 1-2 (the `func_8009D3A4` hook, then the full-queue-drain
fix) made no visible difference -- console output stayed byte-for-byte
identical across both changes, confirmed via multiple fresh clean-terminal
runs. Rather than keep guessing, added live instrumentation directly in
`ultramodern`'s own message-passing code (temporary, submodule-local,
reverted after -- same pattern as the earlier `sp.cpp` gfx-task diagnostic
from round 60): round 65 part 3 confirmed the VI thread keeps attempting
to enqueue a message every tick, continuously, forever (`cur_state->mq`
stays valid at `0x80222930`, never null). Round 65 parts 4-5 then
instrumented `dequeue_external_messages` directly and found the real
picture: delivery to `0x80222930` was **not** stuck after the first
message -- it kept succeeding repeatedly (20+ successful `do_send` calls
to that exact queue over one run, confirmed via an uncapped, targeted log
line). `func_800A1290`'s own repeated "stuck at the same `osRecvMesg`"
debugger samples were never evidence of a real deadlock -- a fast,
healthy event dispatcher that spends nearly all its time idle between
messages looks identical to a stuck one under casual Break-All sampling.
**Rounds 65 parts 1-2's hook and drain-starvation fix are harmless but
were never the actual fix** -- left in place (draining the whole queue in
one pass is a strict improvement regardless), but the real bug was
elsewhere the entire time.

Traced the actual blocker by reading `func_800A140C` (what
`func_800A1290` dispatches to, confirmed earlier) in full: it gates
building a new gfx task on a flag at `0x801147E8`, read via
`func_80097660` and only proceeding if non-zero. Only one other function
(`func_80097844`) ever writes a non-zero value there; `func_800976AC`
clears it back to 0. Reading `func_80097844` found a *fifth*
unyielding-poll-loop-class bug (same family as rounds 50/51/53/60's
`func_80098B40`/`func_800A1384`/`func_80079FF0`), but structurally
different in a way that matters: those three all re-read memory every
iteration (`while (*ptr == 0) {}`), so a bare yield was enough. This one
loads the flag into `$v0` *once* before the loop
(`RecompiledFuncs/funcs_5.c:5332`), then `bne $v0, zero, L_800978D8`
(`:5344`) spins on that stale register copy forever -- never rereading
memory, no OS call inside -- so a plain yield would only turn a
CPU-pegging infinite loop into a yielding-but-still-infinite one. This
function only reaches the spin if called while the flag is already
non-zero (a race the cooperative, one-thread-at-a-time scheduler can
expose even where real N64 hardware's actual RSP/CPU timing apparently
never did).

**Fix:** `battletanxga.us.rev0.toml`'s hook at this loop (`func_80097844`,
`before_vram = 0x800978D8`) does two things, not one: calls
`btga_yield_via_priority_drop` (to actually let `func_800976AC`'s thread
run and clear the flag), *and* recomputes `ctx->r2` via the exact same
`lui`+`lw` the loop's own entry used
(`ctx->r2 = MEM_W(S32(0x8011 << 16), 0x47E8);`), so the loop can actually
observe the flag once it clears instead of checking a permanently-stale
copy.

Verified: regenerated via the local `N64Recomp` (1330 functions, no
errors), confirmed the hook lands exactly at `L_800978D8`
(`RecompiledFuncs/funcs_5.c:5341-5342`), and a full `cmake . && ninja
BattleTanxGARecompiled` build succeeded end-to-end including linking. Not
yet confirmed against a real run.

## 2026-09-30, round 65 (part 2): the round 65 hook unblocked func_800A1290 exactly once, then re-stuck -- root cause was single-message drain starvation, not a missing hook

Round 65's new hook (func_8009D3A4's loop-back label) did have a real
effect on a live run: `func_800A1858`'s own diagnostic
(`[BTGA DEBUG v3]`) printed once where it had printed zero times before --
proof `func_800A1290`'s chain genuinely ran once more. But it then went
straight back to being permanently parked at the exact same `osRecvMesg`
(confirmed via a flagged-thread Continue+Break-All check), and the
diagnostic never printed again even after a patient real-time wait.

Checked `events_context.vi`'s actual live state via the debugger (raw
struct field access -- `events_context.vi.states[events_context.vi.cur_state].mq`
and `...retrace_count`, *not* `get_cur_state()`, which is a real C++
method: evaluating it as a live function call while the app's many
cooperative-scheduler threads were paused triggered "An attempt to abort
the evaluation failed. The process is now in an indeterminate state." --
had to fully stop debugging and confirm no orphaned process was left in
Task Manager before continuing). Confirmed `mq` correctly resolves to
`0x80222930` (a real, valid, non-null pointer -- not the "never
initialized" scenario that would've been the simpler explanation) and
`retrace_count=1`, meaning ultramodern's VI thread (`ultramodern/src/
events.cpp:187`) really should be enqueueing a fresh message for this
queue on every single VI tick, not just once.

Reading `ultramodern/src/mesgqueue.cpp` found the actual cause:
`external_messages` is one shared FIFO (`moodycamel::BlockingConcurrentQueue`)
fed by *every* event source -- VI, AI, SP, DP, Timer, SI all call
`enqueue_external_message_src` into the same queue. `yield_self_1ms`
(what `btga_yield_via_priority_drop` was calling) only pops a single
entry per call (`wait_for_external_message_timed`, `mesgqueue.cpp:61-68`).
If any other source produces faster than our once-per-Game2-loop-
iteration drain rate, the specific VI message `func_800A1290` is waiting
for can end up stuck arbitrarily far back in FIFO order behind a growing
backlog of unrelated messages -- fully explaining one lucky early
delivery (round 65's hook happened to run before any backlog existed)
followed by permanent starvation once one built up.

**Fix:** `btga_yield_via_priority_drop` (`src/main/scheduler_workaround.cpp`)
now calls `dequeue_external_messages` (a plain, non-`extern "C"` but
ordinarily-linkable C++ function already defined in `mesgqueue.cpp:40`,
just never exposed via a header -- declared a matching prototype directly)
instead of `yield_self_1ms`. That function drains the *entire* queue in
one pass (`while (external_messages.try_dequeue(...))`) rather than one
entry, so it can't starve this way regardless of relative production
rates between event sources. This is a strict improvement for the three
existing hook sites too (`func_80098B40`, `func_800A1384` x2,
`func_80079FF0`), not just the new one -- draining more thoroughly can
only help them, never hurt.

Verified: full `ninja BattleTanxGARecompiled` build succeeded end-to-end,
including linking against `dequeue_external_messages` with a
hand-declared prototype (confirms the C++ name-mangling matches the real
symbol). Not yet confirmed against a real run.

## 2026-09-30, round 65: a fourth unyielding-poll-loop-class deadlock, this time a starved external-message drain -- fixed by moving the existing yield hook to code the game actually still runs

Round 64's merged-function fix got the game past `0x800CDAAC`, but the
screen went straight back to a deterministic black-screen freeze (same
three `[sp] Gfx task` lines every run, then silence -- confirmed via a
patient real-time wait, not just a debugger pause artifact). Added a live
diagnostic (`src/game/vi_dispatch_diag.cpp`, called every real VI tick from
the `func_800A1858` `RECOMP_PATCH`) to get an unbiased read on `mq
0x80222930`'s state, since round 52's existing diagnostic
(`btga_debug_check_vi_dispatch`) only ever fires from inside the old
`func_800A1384`/`func_80079FF0` spin-loop hooks the game no longer
revisits -- its silence was never actually informative about this freeze.
The new diagnostic printed *zero* times over a full minute, meaning
`func_800A1858` itself had stopped being called entirely -- the whole
`func_800A1290` (VI-message dispatch) -> `func_800A140C` -> `func_800A1858`
chain had halted, while the game's *other* independent per-frame chain
(`func_8009EEA0` -> `func_8009D3A4` -> `func_8007A0A0` -> `func_8007A818`,
"Game 2" in the debugger) stayed confirmed healthy throughout (repeated
Continue+Break-All samples kept landing on different lines -- verified
`func_8007A818`'s own suspicious-looking loop from round 63 can't actually
be an infinite spin either, since it's bounded by an unconditionally-
incrementing `slti ..., 0x3` index check that must exit within 4
iterations regardless of memory contents; that was a red herring, not a
bug).

Debugger confirmed (flagging the thread row to track it precisely across
Continue+Break-All cycles, since two threads share the "Game 3" label and
are easy to mix up) that `func_800A1290`'s thread was genuinely and
permanently parked at its very first `osRecvMesg`, not merely idle between
messages. Root cause: the same drain gap documented at
`btga_yield_via_priority_drop`'s own definition
(`src/main/scheduler_workaround.cpp`) and round 52's notes below --
ultramodern's VI thread only enqueues into an intermediate
`external_messages` queue; delivery into a real `OSMesgQueue` (waking a
blocked `osRecvMesg`) only happens when *some* game thread calls
`yield_self_1ms`/`wait_for_external_message`. The three existing yield
hooks (`func_80098B40`, `func_800A1384`, `func_80079FF0` -- rounds 50/51/53/
60) provided that drain as a side effect of fixing their own unrelated
spins, but round 64's fix let the game advance past all three of those
functions entirely, so nothing was left draining the queue at all once
that happened.

**Fix:** moved (really, added a fourth instance of) the same
`btga_yield_via_priority_drop` hook to `func_8009D3A4`'s own loop-back
label (`L_8009D3B8`) -- the per-iteration re-entry point of the game's
*other*, still-healthy main per-frame loop (`func_8007A818`'s thread).
This is explicitly not a repeat of round 61's mistake:
`btga_yield_via_priority_drop` takes only `rdram`, never touches `ctx`, so
unlike `recomp_run_ui_callbacks` (which manipulates `ctx` and invokes
arbitrary game code via `LOOKUP_FUNC` using that same `ctx`) it can't
corrupt whatever register-resident locals the hooked function's own logic
is using -- the exact property that already made the three earlier yield
hooks safe via `[[patches.hook]]` throughout rounds 50-60. (A short-lived
detour: first tried wiring the drain into the `func_800A1858`
`RECOMP_PATCH` itself, before realizing that function is *downstream* of
the very thread that's stuck -- if `func_800A1290` never wakes, it never
dispatches down to `func_800A1858`, so a fix placed there would never
execute. Reverted that attempt; the round 65 diagnostic function stays, and
should start actually printing once this real fix lets the chain run
again.)

Verified: regenerated via the local `N64Recomp` (1330 functions, no
errors), confirmed the hook lands exactly at `L_8009D3B8` in
`RecompiledFuncs/funcs_6.c`, and a full `cmake . && ninja
BattleTanxGARecompiled` build succeeded end-to-end including linking. Not
yet confirmed against a real run.

## 2026-09-30, round 64: the "render freeze" wasn't a render bug -- it was a tenth merged-function boundary the game hadn't reached until round 62's fix let it

Round 63 ended with a live theory (RT64 HLE gap, or the documented USA
boot-timing race) for why the screen stayed frozen despite healthy game
logic and continuous gfx task submission. Turned out to be neither.

While setting a real breakpoint to check round 63's spin-loop suspicion in
`func_8007A818` (`RecompiledFuncs/funcs_0.c:6198`), continuing past it let
real time pass -- and the game's own boot sequence, now actually able to
progress thanks to round 62's `recomp_run_ui_callbacks` fix, ran far enough
to hit a genuinely new crash: `Failed to find function at 0x800CDAAC` /
`Assertion failed: false, ... librecomp/src/overlays.cpp, line 368`
(librecomp's `abort()` path for an unresolved indirect call) -- the exact
same failure mode as every prior merged-function-boundary bug this project
has fixed (rounds 39-46, 54-56, 59). The "frozen screen" was never a
rendering bug at all: the game was stuck *earlier*, in a state that never
called this address, until round 62 let it advance far enough to actually
reach and crash on it. Round 63's `func_8007A818`/USA-boot-race/RT64
theories are retired as red herrings -- noted here so no one re-investigates
them.

`func_800CD970` (declared `0x400` bytes) turned out to be twelve functions
back to back, with `0x800CDAAC` (the crashing indirect-call target) as the
third. Verified with the same automated `jr $ra`-boundary scan used for
rounds 56/59's multi-way splits (parse every instruction address, propose a
boundary right after each `jr $ra` + delay slot, confirm no branch/jump
crosses a proposed boundary) -- clean with no violations, sizes summing to
exactly `0x400`. Fixed via the normal `syms.toml` split (twelve entries
replacing one, `BattleTanxGASyms/battletanxga.us.rev0.syms.toml`), no
`manual_funcs`/`ignored` needed. Verified: regenerated via the local
`N64Recomp` (1330 functions, no errors), confirmed all eleven new functions
compile separately (`RecompiledFuncs/funcs_13.c:4846` on), and a full
`cmake . && ninja BattleTanxGARecompiled` build succeeded end-to-end
including linking. Not yet confirmed against a real run.

## 2026-09-30, round 63: round 62's fix confirmed working correctly, but a separate, pre-existing render-freeze bug is now the actual blocker

First, real Windows toolchain setup problems had to be solved before round 62
could even be tested (all fixed, documented here since they'll recur for
anyone else setting this up): neither Visual Studio's bundled "C++ Clang
Compiler for Windows" nor the official llvm.org Windows installer include
the MIPS backend (`clang -print-targets` lists aarch64/arm/x86/riscv/wasm/
bpf/nvptx on both, no mips) -- fixed by routing the `patches/` build through
WSL specifically on Windows (`CMakeLists.txt`, `PATCHES_MAKE_COMMAND`).
Separately, live debugging the running game needed: (1) `Debug -> Attach to
Process` with the code type explicitly forced to **Native** (it was
defaulting to "Automatically determine," which silently produced a
non-functional debug session -- empty call stacks and "the current frame
does not support evaluating expressions" for *every* thread, not just the
one being investigated); (2) a genuine Debug build (`CMAKE_BUILD_TYPE`
was cached as `Release` from early in this project's history --
`cmake -B build -DCMAKE_BUILD_TYPE=Debug` was needed before the debugger
could unwind any stack at all, confirmed via Debug -> Windows -> Modules
showing "Binary was not built with debug information" beforehand).

**Round 62's fix is confirmed correct on a real run**, via multiple
independent signals: the console's `[BTGA DEBUG]` print now shows
`is_game_started=1` (previously never seen), and behavior is no longer
deterministic run-to-run in the way a permanently-inert callback queue
would produce -- one run reached and got stuck on the static 3DO
publisher splash image (never seen before this fix), other runs still show
plain black. This is consistent with round 61's theory being *right* that
`recomp_run_ui_callbacks` needing to fire is what let the "start game"
click's queued transition actually happen for the first time, genuinely
advancing the boot sequence past where it could ever previously reach.

**But the underlying frozen-screen symptom itself persists**, and a live
debugging session (once the toolchain issues above were fixed) shows this
is a *different*, likely pre-existing bug, not something round 62
introduced or something UI-callback-shaped:
- The real per-frame game-logic thread (`func_8009EEA0` -> `func_8009D3A4`
  -> `func_8007A0A0` -> `func_8007A818`) is confirmed healthy, not
  deadlocked -- repeated Continue+Break-All samples show it genuinely
  executing different lines each time, same as the established-good
  baseline from rounds 50-60.
- `[sp] osSpTaskStartGo`/`Gfx task` prints (the same temporary diagnostic
  from round 60) confirm real gfx tasks are still being submitted
  continuously while frozen. **This is not new evidence of health** --
  the exact same signature (continuous submission, frozen screen) was
  already the confirmed state in round 61 *before* today's fix, so this
  alone doesn't distinguish "boot stuck" from "real gameplay stuck." The
  two repeating buffer addresses (`0x801293E0`/`0x80129428`) are most
  likely just this game's fixed pair of framebuffers reused for every
  frame regardless of content -- their repetition isn't diagnostic of
  whether the visible picture is actually changing.
- No GPU driver TDR/reset in Windows Event Viewer, no startup warnings
  from the graphics backend, and the host's SDL event loop is confirmed
  genuinely alive (USB controller hot-plug/unplug is detected and logged
  live while the screen is frozen) -- rules out a full application hang
  or a GPU device-removed scenario.
- `RT64::PresentQueue::threadLoop()`'s own internals aren't visible in the
  debugger (collapsed under "[External Code]" -- RT64 likely lacks debug
  info regardless of this project's own `CMAKE_BUILD_TYPE`). `rt64.log`
  doesn't get created by this project's integration at all (that log path
  is wired up in `RT64::Application`'s own standalone-player code path,
  which this project's `lib/RecompFrontend/recompui/src/renderer/
  rt64_render_context.cpp` integration doesn't appear to use), so that
  avenue for RT64-side diagnostics is a dead end as currently wired.
- `func_8007A818` (`RecompiledFuncs/funcs_0.c:6186`) has a real,
  suspicious-looking construct right at its start (`0x8007A824`-
  `0x8007A828`): `$t0` is loaded from `[$a1+0xB0]` exactly once, then a
  `bne $t0, $a3, L_8007A828` loop branches back to *itself* with `$t0`
  never reloaded inside the loop -- a genuinely unconditional infinite
  spin if `$t0 != -1` (`$a3`) the first time it's checked, same general
  shape as the scheduler-gap bugs fixed in rounds 50-53/60. **Not yet
  confirmed this is actually being hit** -- the function's own varying
  line numbers across breaks are equally explained by its other,
  genuinely-bounded logic below this point (a small fixed-iteration
  search over up to 3 fields at `+0xB2`/`+0xB4`/`+0xB6`, repeated for what
  looks like multiple controller-status channels). Needs a real breakpoint
  at `0x8007A828` specifically (not just sampled Break-All snapshots) to
  confirm whether it's ever actually entered during the freeze, before
  concluding this is the cause rather than a red herring.

**Leading theories for next session, not yet tested:**
1. The already-documented USA boot-timing race (`patches/README.md`) --
   `osContInit` called before libultra's VI-timer list finishes
   initializing, per two independent emulator projects' own writeups
   (n64js PR #123, mupen64plus-core issue #283). The "stuck exactly on the
   boot/publisher splash" symptom matches this well. Not yet located in
   this ROM's own symbol map (same status as when `patches/README.md` was
   originally written) -- next step would be finding the real equivalent
   of n64js's patched branch (right after the IPL3 checksum check) in this
   game's actual boot code, which the resident-code addresses established
   very early in this project (`syms/rom_info.md`) should make tractable
   now that real symbols/disassembly exist for far more of the ROM than
   when that README note was first written.
2. RT64's HLE graphics-command interpreter failing to correctly process
   something in this game's specific display lists (an unusual GBI/F3D
   microcode variant or command sequence), silently leaving the
   framebuffer showing whatever was last successfully drawn while still
   "succeeding" at the task-submission level every frame. Harder to
   pursue without GPU-level tooling (RenderDoc/PIX) this session didn't
   attempt.

Either way: **round 62's actual deliverable (the ELF patches toolchain and
the `recomp_run_ui_callbacks` wiring) should be considered done and
correct** -- what's left is a distinct, likely pre-existing rendering/boot
bug that happened to be masked by the UI-callback gap until now.

## 2026-09-29, round 62: stood up the ELF-based `patches/` toolchain and properly wired `recomp_run_ui_callbacks` via a real RECOMP_PATCH

Round 61's `[[patches.hook]]` shortcut was reverted for causing a worse
regression (a real Windows app hang instead of merely-unresponsive UI) --
see that entry below for the full root cause. This round does it properly:
a complete, minimal version of BanjoRecomp's ELF-based patch pipeline
(cross-compile real C to MIPS object code via clang, link it with
`ld.lld` against dummy absolute-address symbols, then run it back through
N64Recomp as a *second*, separate input), built from scratch for this
project rather than copied wholesale (BanjoRecomp's own `patches.h`
depends on a vendored `bk-decomp` SDK-headers submodule this project
doesn't have).

New files, all under `patches/` unless noted:
- `patches.h`: `RECOMP_PATCH`/`RECOMP_EXPORT` section attributes, the
  `osViBlack`/`osViSwapBuffer` -> `_recomp` renames patch code needs to
  call the stock runtime, and a `typedef int bool` shim for the freestanding
  MIPS build (no `<stdbool.h>` under `-nostdinc`) that the already-existing
  `recompui_event_structs.h` needs.
- `patch_helpers.h`: `DECLARE_FUNC`, which gives one declaration valid on
  both sides of the ABI -- a plain prototype when compiled as real MIPS
  (`-DMIPS`, this directory's own build), the real recompiled-function
  signature `(uint8_t* rdram, recomp_context* ctx)` otherwise (host C++).
- `ui_funcs.h` (already existed as a placeholder for recompui's "forced
  game includes" hook): added the actual `DECLARE_FUNC(void,
  recomp_run_ui_callbacks);` declaration, now that there's a real patch to
  use it.
- `recompui_patches.c`: `RECOMP_PATCH void func_800A1858(...)` -- see
  below.
- `patches.toml` (project root): the second N64Recomp input, `elf_path`
  instead of `rom_file_path`/`symbols_file_path`, `func_reference_syms_file`
  pointed at the same `BattleTanxGASyms/battletanxga.us.rev0.syms.toml` the
  main recompile uses so patch code can call original game functions by
  name.
- `Makefile`, `patches.ld`, `syms.ld`, `include/PR/*.h` already existed
  from round 22's scaffolding (`PROGRESS.md` item 8) and needed no changes
  -- `syms.ld` already had dummy addresses reserved for
  `recomp_run_ui_callbacks`, `osViBlack_recomp` and `osViSwapBuffer_recomp`
  specifically, confirming this was anticipated back then.

**Patch target:** `func_800A1858` (`RecompiledFuncs/funcs_8.c:1191`, real
address confirmed in the syms table at `0x800A1858`, size `0x78`) -- this
game's VI-swap-throttle routine, reached once per real VI tick
(`func_800A1290`'s VI-message dispatch -> `func_800A140C` -> here, traced
back in round 52) and the only place that calls `osViSwapBuffer`. Fully
reimplemented (not stubbed) from the disassembly: `recomp_run_ui_callbacks()`
unconditionally first, then the original's real logic -- an early return if
a `u16` "pending swap count" hasn't reached a `u16` "threshold" (both raw
offsets into the same state pointer the original indexed, `0x1F0`/`0x1EC` --
no recovered struct type for this yet, so read via `u16*` pointer casts
matching the disassembly exactly rather than guessed field names), then
`func_8007AF84(1)` (an original, un-patched game function, called by name --
resolved through `func_reference_syms_file` like BanjoRecomp's patches call
their own original functions), a conditional `osViBlack(0)` gated on a
one-shot `0x1F2` flag, and finally `osViSwapBuffer(...)` and clearing the
pending-swap counter.

**Why this function and not another `[[patches.hook]]` spot:** a
`RECOMP_PATCH` fully *replaces* a function at its real call boundary (the
existing `jal 0x800A1858` sites already save/restore their own registers
around a genuine call, same as any other function call) instead of
splicing raw text into the *middle* of a function's body with no register
preservation -- exactly the distinction round 61's regression came from.

**Duplicate-symbol snag and why it's not a real problem:** the ROM's own
recompile (`RecompiledFuncs/funcs_8.c`) still generates its own
`func_800A1858` body too (nothing in `battletanxga.us.rev0.toml` tells it
to skip that address) -- N64Recomp's `RECOMP_PATCH` mechanism relies on
`recomp.h`'s `RECOMP_FUNC` being a *weak* symbol so the linker silently
keeps whichever definition it sees first (`PatchesLib` is listed before
`RecompiledFuncs` in `CMakeLists.txt`'s link line already, from round 22).
That's only true for `recomp.h`'s Clang branch (`extern inline
__attribute__((weak,noinline))`) -- the GCC branch (`__attribute__((noipa,
...))`) has no weak linkage, so a build configured with plain GCC hits a
hard `multiple definition of 'func_800A1858'` linker error. Confirmed this
sandbox's default `cmake` configure silently picked up GCC and hit exactly
that error; not a real project regression, since `CMakeLists.txt` already
requires clang-cl specifically on Windows (see its own top-of-file NOTE)
and this project has never targeted plain MSVC `cl.exe` or GCC on Linux as
supported toolchains. Reconfigured a clean build with
`-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++` to match the
project's actual required toolchain and confirmed: `PatchesLib` builds,
the full `BattleTanxGARecompiled` link succeeds, and disassembling the
final binary's `func_800A1858` symbol shows it resolved to the patch's
version (calls `recomp_run_ui_callbacks`, `func_8007AF84`, `osViBlack_recomp`,
`osViSwapBuffer_recomp` in exactly the order the patch source has them --
not the original's own body). Not yet confirmed against a real run --
that needs the user's Windows machine (clang-cl + `ld.lld`/GNU `make`, or
an equivalent driving the same three `patches/` build commands, need to be
available there; see PROGRESS.md for what to confirm next).

## 2026-09-29, round 61 (REVERTED): recompui's per-frame UI callback pump was never wired up; a same-context mid-body injection made things worse, not better

Round 60's fix cleared the last known unyielding poll loop. The game now
boots, the menu works, and clicking into the game genuinely runs without
crashing -- confirmed via debugger: the main game-logic thread cycles
through many different functions each sample (not stuck anywhere), CPU
sits at a steady ~10% (one core, matching normal per-frame work, not a
spin), and `[sp] osSpTaskStartGo`/`Gfx task` prints (enabled via a
temporary local diagnostic in `librecomp/src/sp.cpp`, reverted after
verifying) confirmed the game is genuinely submitting real display lists
every frame, alternating between two buffers as expected.

But the screen goes solid black once in-game and never changes, and
neither clicking around nor keypresses (Escape/Enter) do anything --
including the window's own close button, which normally still works fine
pre-game-start (confirmed: `SDL_QUIT`'s handler,
`lib/RecompFrontend/recompinput/src/input_events.cpp:107-116`, calls
`ultramodern::quit()` directly before the game has started, but opens a
`recompui::open_quit_game_prompt()` confirmation dialog afterward --
which never visibly appears or responds to any input once the game is
running).

Traced this to `recomp_run_ui_callbacks`
(`lib/RecompFrontend/recompui/src/api/ui_api_events.cpp:102`) -- the
function that pumps/renders recompui's UI layer (buttons, dialogs, text)
each frame -- never being called anywhere in this project. Confirmed via
BanjoRecomp (the reference project used throughout this whole session)
that this is a required wiring step, not something that happens
automatically: Banjo's `patches/recompui_patches.c` `RECOMP_PATCH`es a
per-frame game function specifically to call it, via Banjo's full
ELF-based `patches/` toolchain (which this project has never set up --
`patches/` has no sources, `patches.toml` doesn't exist; see this file's
own `[patches]` section notes). Without this call ever happening, the
main menu's UI apparently renders through a separate, simpler path during
startup (menu interaction was confirmed working many rounds ago), but
nothing UI-related -- including the quit-confirmation prompt -- ever gets
pumped again once real gameplay's own per-frame loop takes over.

**Fix:** rather than standing up Banjo's full ELF-based patch toolchain
from scratch, used the already-proven `[[patches.hook]]` mechanism to
inject the same call directly into the game's own main per-frame loop --
`func_8009D3A4` (entry point `func_8009EEA0`, this whole session's main
loop thread), at its own loop-back label `L_8009D3B8` (confirmed reached
exactly once per iteration via its own `goto L_8009D3B8`,
`funcs_6.c:12890-12893`). `battletanxga.us.rev0.toml`:
```
[[patches.hook]]
func = "func_8009D3A4"
before_vram = 0x8009D3B8
text = """
    { extern void recomp_run_ui_callbacks(uint8_t *rdram, recomp_context *ctx); recomp_run_ui_callbacks(rdram, ctx); }
"""
```
Verified: regenerated via the local `N64RecompCLI`, confirmed the hook
lands correctly at the loop label, and a full `cmake -S . -B build &&
ninja BattleTanxGARecompiled` build succeeded end-to-end including
linking (confirming `recomp_run_ui_callbacks` resolves against
RecompFrontend/recompui).

**On a real run: made things worse, not better.** The screen behaved the
same (black, unresponsive), but Windows now flagged a genuine app hang
(`Hang type: Top level window is idle`) where before it had been merely
unresponsive-but-stable (no hang flagged, steady ~10% CPU, message pump
confirmed running). Root cause: `recomp_run_ui_callbacks` can call
`LOOKUP_FUNC(cur_callback.callback.callback)(rdram, ctx)` -- executing
whatever real, compiled game function is queued as a UI callback (e.g.
the quit prompt's button handlers), using the *same* `ctx` as whatever's
mid-execution at the call site. `[[patches.hook]]` splices raw C text into
the *middle* of an existing function's body -- it is not a real call
boundary with compiler-managed register save/restore -- so nothing
protects `func_8009D3A4`'s own register-resident locals (`s0`-`s7`, used
throughout its real per-frame logic) from being clobbered by whatever a
fired callback does. **Reverted** (`battletanxga.us.rev0.toml`, replaced
with an explanatory comment in place of the hook).

Real fix likely needs BanjoRecomp's actual approach: a full `RECOMP_PATCH`
(complete function *replacement*, which gets proper register preservation
at its own genuine call boundary, since the call site it's inserted at was
already a real `jal` in the original code) via the ELF-based `patches/`
toolchain this project has never set up (`patches/` has no sources,
`patches.toml` doesn't exist) -- not a same-context mid-body injection via
`[[patches.hook]]`. Setting that toolchain up (a cross-compiling
clang+ld.lld pipeline, `patches.toml`, `syms.ld`, etc., matching
BanjoRecomp's own `patches/` directory) is a real, scoped next step for
whoever picks this up, distinct from everything else in this session.

## 2026-09-28, round 60: third unyielding poll loop found, same fix applied

After rounds 50-59 cleared every downstream blocker, the same thread
(entry point `func_8009EEA0`) progressed further and hit a third bare
unyielding poll loop -- same class as `func_80098B40`/`func_800A1384`:
`func_80079FF0` is a plain `while (*(int32_t*)(0x800114F8 + 0xC4) == 0)
{}` (its own loop label `L_8007A014`), no OS call inside it at all.
Applied the same proven fix: a `[[patches.hook]]` calling
`btga_yield_via_priority_drop` at the loop's own label. Verified:
regenerated via the local `N64RecompCLI`, confirmed the hook lands
correctly right after the label, and a full `ninja BattleTanxGARecompiled`
build succeeded end-to-end. Not yet confirmed against a real run.

## 2026-09-28, round 59: ninth confirmed merged-function boundary -- a seven-way split

Round 58's audio-chain short-circuit worked (no more access violations
there). Next crash: `Failed to find function at 0x800BFD40`.
`func_800BFCA4` (declared `0x1f0`) turned out to be seven small functions
back to back -- itself plus six tiny accessor-style functions (sizes
`0x24`/`0x20`/`0x10`/`0x10`/`0xa8`/`0x48`). Verified with the same
automated approach as round 56's three-way split (every `jr $ra` found,
boundaries proposed right after each, confirmed no branch/jump crosses
any proposed boundary), scaled up for a 7-way split. Sizes sum to
`0x1f0`, matching the original exactly. Fixed via the normal `syms.toml`
split, no `manual_funcs`/`ignored` needed. Verified: regenerated via the
local `N64RecompCLI`, confirmed all seven functions compile separately,
and a full `ninja BattleTanxGARecompiled` build succeeded end-to-end. Not
yet confirmed against a real run.

## 2026-09-28, round 58: short-circuited the whole audio-command-list chain at its entry point instead of chasing internal DSP crashes one at a time

Round 57's `n_alEnvmixerPull` fix (pass the output pointer through
unchanged) wasn't enough by itself: the very next test hit another access
violation, one call deeper, inside `_n_saveBuffer` -- a fully real,
successfully-decompiled function (not a stub), part of the same call
chain: `func_801025C0` -> `func_801028B0` -> `func_80102900` -> a
per-voice-type indirect dispatch -> `func_80101320` ->
`n_alEnvmixerPull`/`_n_saveBuffer`. Every step in this chain follows the
same pattern -- write a typed command header, advance a running buffer
pointer, return the new position for the next step -- building what's
almost certainly an RSP audio command list. Continuing to patch each
internal function's pointer arithmetic one crash at a time risked an
open-ended number of further crashes in genuinely undocumented,
bit-packed DSP internals this project has no real implementation of.

Instead, found and used the chain's own existing "nothing to do" contract
at its entry point. Disassembly of `func_801025C0` shows an early check
that, when false, just writes `0` to an output parameter (`a1`, a pointer
to a caller-local "command count") and returns -- and its caller
(`RecompiledFuncs/funcs_18.c`, around the `0x800FF788` call site) reads
that count back afterward and skips submitting anything further when it's
`0`. This isn't a guessed replacement -- it's the game's own real
no-audio-this-frame behavior, confirmed by reading both sides of the call.

**Fix:** added `func_801025C0` to the `ignored` list alongside
`n_alEnvmixerPull` (`battletanxga.us.rev0.toml`), and wrote
`src/game/func_801025C0_stub.cpp`: `extern "C" void func_801025C0(...) {
MEM_W(0, ctx->r5) = 0; }` -- unconditionally takes the real "nothing to
process" path rather than only when the original condition happened to be
false. Result: no audio commands get built this frame (silence, same as
round 57's gap), but the entire deep DSP chain underneath it is bypassed
rather than needing to be individually verified safe. Verified: regenerated
via the local `N64RecompCLI`, confirmed `func_801025C0` no longer has a
generated body (only the call site remains, matching the `ignored`
pattern), and a full `cmake -S . -B build && ninja BattleTanxGARecompiled`
build succeeded end-to-end including linking. Not yet confirmed against a
real run.

## 2026-09-28, round 57: real crash (access violation) -- the long-known n_alEnvmixerPull audio gap finally got exercised; fixed by switching it from `stubbed` to `ignored` with a hand-written pass-through

Round 56's fix got the game past every "Failed to find function" merged-
boundary crash and into a genuinely different failure: a Windows access
violation (`0xc0000005`) inside `func_80101320` (the very function round 56
just split out), caught live via the debugger at
`MEM_W(0X0, ctx->r3) = ctx->r7;` -- a write through a corrupted pointer.

Traced the corruption back two call levels: `func_80101320` calls
`func_800FFA90`, which loops calling `n_alEnvmixerPull` and uses its
return value (`$v0`/`ctx->r2`) as an advanced output-buffer pointer for
the next iteration (and as its own return value). `n_alEnvmixerPull` has
been in the `stubs` list since round 21-22 (N64Recomp can't statically
decompile it -- a computed jump table whose size it can't determine) --
but a `stubs` entry generates a completely *empty* function body that
touches nothing, so `$v0` after the "call" just retains whatever it held
beforehand (a small loop-count integer from earlier in `func_800FFA90`,
not a pointer). That stale garbage value propagates up as the return
value and gets used as a write address two calls later, crashing. Round
21-22's own note already flagged this as "a real gap to revisit once real
audio is being worked on, not dead code like the others in this list" --
this is exactly that moment, now that the audio thread's real processing
loop is actually being reached.

**Fix:** moved `n_alEnvmixerPull` out of `stubs` and into a new `ignored`
list (`battletanxga.us.rev0.toml`'s `[patches]` table) -- unlike
`stubbed`, an `ignored` function skips N64Recomp's decompilation (and the
jump-table analysis that made it unanalyzable) entirely, expecting the
project to supply its own native implementation. Added
`src/game/n_alEnvmixerPull_stub.cpp`: `extern "C" void n_alEnvmixerPull(...)
{ ctx->r2 = ctx->r6; }` -- passes the output-buffer pointer through
unchanged (silence/no mixing instead of real audio, but the pointer chain
stays valid, matching "wrote zero bytes" rather than a guessed-and-possibly-
wrong advance amount). This is purely project-owned code, no submodule
patch needed this time. `func_801000B0` (round 22's other stub, sharing
the same unanalyzable jump table) is left untouched in `stubs` -- it's
reached only via a direct branch-into-interior from within
`n_alEnvmixerPull`'s own byte range, a different situation not currently
exercised by any live crash.

Verified: regenerated via the local `N64RecompCLI` (no jump-table error
this time, confirming `ignored` genuinely skips that analysis), confirmed
`n_alEnvmixerPull` no longer has a generated body/declaration
(`RecompiledFuncs/funcs.h`, `funcs_19.c` -- only the call site remains),
and a full `cmake -S . -B build && ninja BattleTanxGARecompiled` build
succeeded end-to-end, including linking the final executable (confirming
the hand-written symbol resolves correctly against the implicit-
declaration call site in the generated C). Not yet confirmed against a
real run.

## 2026-09-28, round 56: eighth confirmed merged-function boundary -- this one a three-way split

Next crash after round 55's fix: `Failed to find function at 0x80101320`.
`n_alResampleParam` (declared `0x524`) turned out to be *three* clean
functions back to back: itself (`0x24`, a tiny trampoline that just calls
another function and returns 0), an unnamed `func_80101320` (`0x310`, the
runtime's actual failing lookup target), and an unnamed `func_80101630`
(`0x1f0`, ending exactly at the original declared boundary with no
leftover padding). `0x24+0x310+0x1f0 = 0x524`, matching the original
exactly. Verified with an automated boundary-crossing scan (parsed every
`beq`/`bne`/`bgez`/etc. and `j` target in the full disassembly range and
confirmed none crosses from one proposed function into another) rather
than eyeballing it, given this was a 3-way split instead of the usual 2.
Fixed via the normal `syms.toml` split, no `manual_funcs` needed. Verified:
regenerated via the local `N64RecompCLI`, confirmed all three functions
compile separately (`RecompiledFuncs/funcs_19.c:3887`, `:3915`, `:4401`),
and a full `ninja BattleTanxGARecompiled` build succeeded end-to-end. Not
yet confirmed against a real run.

## 2026-09-28, round 55: seventh confirmed merged-function boundary, same class as rounds 39-46

Round 54's `func_8009F02C` `manual_funcs` fix confirmed working (that
specific crash stopped happening). Next crash: `Failed to find function at
0x800FC02C`. Unlike round 54, this one *is* the ordinary merged-function
pattern: `player_text_1AE0` (declared `0x388`, an n64sym signature-match
name per the syms.toml file's own caveat that such names aren't
necessarily real function starts) disassembles to two complete, clean
functions back to back -- itself (`0x98`, a small div-with-overflow-guard
helper ending in `jr $ra`/`addiu $sp,$sp,0x18`) and an unnamed
`func_800FC02C` (`0x2f0`, ending in its own `jr $ra`/`addiu $sp,$sp,0x30`)
-- `0x98 + 0x2f0 = 0x388`, matching the original declared size exactly,
with every internal branch in both halves staying inside its own range.
Fixed via the normal `syms.toml` split (`BattleTanxGASyms/
battletanxga.us.rev0.syms.toml`), no `manual_funcs`/N64Recomp source patch
needed this time. Verified: regenerated via the local `N64RecompCLI`,
confirmed both `player_text_1AE0` and `func_800FC02C` compile as separate
functions (`RecompiledFuncs/funcs_17.c:7476` and `:7586`), and a full
`ninja BattleTanxGARecompiled` build succeeded end-to-end. Not yet
confirmed against a real run.

## 2026-09-28, round 54: the scheduler deadlock is fully resolved -- new bug class, a "shared tail code" merged-function variant that needs a manual_funcs registration (and a required local N64Recomp source patch)

Round 53's second yield fix worked: the game got past the entire rounds
47-53 threading deadlock and crashed with a *new* error --
`Failed to find function at 0x8009F02C` (`librecomp/src/overlays.cpp:368`'s
`get_function()`, the runtime resolver for genuinely indirect calls) --
confirming real forward progress into new code.

This looked like the same merged-function-boundary bug as rounds 39-46 at
first, but it isn't. `0x8009F02C` sits mid-instruction-stream inside the
already-declared `func_8009EFD4` (it's literally the delay slot right after
`j 0x8009F048` at `0x8009F028`). Tried the normal fix (a `syms.toml` split)
and N64Recomp itself refused it outright: `func_8009EFD4`'s own internal
control flow branches to `0x8009F030` *and* jumps to `0x8009F048` -- two
different interior offsets of what the split would have carved out --
("branching outside of the function" / "Unhandled branch"). This is a
genuinely different bug shape: real shared/reused tail code, reachable both
as a normal fallthrough continuation of `func_8009EFD4` *and* as an
independent external entry point via an indirect call elsewhere in the ROM
-- not a case of the decompiler mis-drawing one function's boundary.

**The right tool turned out to already exist in N64Recomp**: `manual_funcs`,
a top-level config array (`N64Recomp/src/config.cpp`'s `get_manual_funcs`)
that registers an *additional*, independently-compiled function at a given
vram+size, coexisting with an already-declared overlapping function rather
than replacing it (`N64Recomp/src/main.cpp`'s `add_manual_functions`) --
exactly the "same bytes, reachable from two different entry addresses"
case here. Added it (`battletanxga.us.rev0.toml`'s `[input]` table):
```
manual_funcs = [
    { name = "func_8009F02C", section = ".resident_first_mb", vram = 0x8009f02c, size = 0x38 },
]
```
(size 0x38 chosen by disassembling forward from `0x8009F02C` to its own
clean `jr $ra` at `0x8009F05C` -- straight-line code, no branches leaving
that range, so it compiles as a fully self-contained unit on its own.)

**Caught by testing before telling the user, not by inspection**: adding
this to the TOML alone did nothing (`Function count` stayed at 1310,
identical with or without the entry) -- traced it to `add_manual_functions`
only being called from the *ELF-input* branch of `N64Recomp/src/main.cpp`
(guarded by `if (!config.elf_path.empty())`), never from the *ROM +
symbols-file* branch this project actually uses. Since N64RecompCLI is a
pure local codegen tool in this sandbox -- only the `RecompiledFuncs/*.c`
it generates gets committed/built, never the tool's own source -- patched
`N64Recomp/src/main.cpp` locally to also call `add_manual_functions` in the
ROM branch, rebuilt N64RecompCLI locally, regenerated, and confirmed
`Function count` went 1310 -> 1311 with `func_8009F02C` now present in
both `RecompiledFuncs/funcs_23.c` (a clean, self-contained translation
matching the hand-disassembled bytes exactly) and `recomp_overlays.inl`'s
lookup table. Full `ninja BattleTanxGARecompiled` build succeeded
end-to-end. Reverted the local `N64Recomp/src/main.cpp` patch afterward
(`RecompiledFuncs/` is gitignored -- nothing from this sandbox's own
regeneration gets committed either way).

**This local patch is required for the user's own regeneration too** --
their `N64Recomp.exe` is built from the same unmodified upstream submodule
source, so without this same source change, their build would silently
ignore `manual_funcs` exactly like this sandbox did on the first attempt,
and they'd hit the identical crash again. Gave them the equivalent
PowerShell script (same idempotent, marker-checked pattern used for the
RT64 submodule edits earlier in this project) to apply locally before
regenerating, since `lib/N64ModernRuntime` (and its nested `N64Recomp`) are
real git submodules whose edits can't be committed/pushed through this
project's normal workflow.

Not yet confirmed against a real run.

## 2026-09-28, round 53: found the real reason func_800A1290 never runs -- round 51's yield only covered one of func_800A1384's two loop-back paths

The round 52 (part 4) VI-dispatch diagnostic printed once
(`is_game_started=1`, `mq 0x80222930: validCount=0 msgCount=8`) and then
never printed again even after 15-20+ seconds of the game genuinely
running (confirmed debugger-free, confirmed CPU still pegged at ~10%
i.e. one core, so something was still actively spinning). That combination
-- still spinning, but our own diagnostic (inside
`btga_yield_via_priority_drop`) never firing again -- meant the active
code had stopped calling our yield helper entirely, despite still being in
`func_800A1384` (confirmed via a fresh debugger stack: still
`func_800A1384` -> `func_800BF80C` -> `func_8009D3A4` -> `func_8009EEA0`,
same as every round since 51).

Root cause: `func_800A1384` has a second loop-back path round 51 missed.
After the bounded 32-iteration inner copy (`L_800A139C`,
`RecompiledFuncs/funcs_8.c`) finishes one pass, a field check at vram
`0x800A13F8` (`sp+0x1F0 < 5`) can jump directly back to `L_800A139C`
*without* ever passing back through `L_800A1398` (the outer label round 51
put the only yield at) -- so once this specific branch starts getting
taken repeatedly, the function falls into a tight, entirely un-yielding
cycle that our round 51 fix never touches again. That's a "not unique to
this one spin site" case within a single already-patched function, not
a new function.

**Fix:** added a second `[[patches.hook]]` for `func_800A1384`, this time
at `before_vram = 0x800A139C` (the inner loop's own label) -- both loop-back
paths converge on this exact address, so there's no way to target only the
bypass path; the yield now also fires on every 16-byte inner-copy
iteration (up to 32x per outer pass) rather than just once. That's a real
per-pass slowdown on this one copy loop, but negligible next to hanging
indefinitely, and it stops firing at all once whatever this loop polls for
is finally satisfied. Verified: regenerated via the local `N64RecompCLI`,
confirmed both hooks land correctly at their respective labels
(`funcs_8.c:219-226`), and a full `ninja BattleTanxGARecompiled` build
succeeded end-to-end. Not yet confirmed against a real run.

## 2026-09-28, round 52 (part 4): the corrected diagnostic shows the queue is properly created; traced the full delivery chain and added a live VI-dispatch diagnostic

The corrected (sign-extension-fixed) diagnostic printed `msgCount=2,
msg=0x80217048` for mq `0x80217030` -- exactly matching `func_800985A0`'s
`osCreateMesgQueue(0x80217030, 0x80217048, count=2)` call
(`RecompiledFuncs/funcs_5.c:7717-7733`). So the queue is genuinely fine;
it's just never receiving anything. Traced the actual sender by searching
every `osSendMesg`/`osJamMesg` and `osSetEventMesg`/`osViSetEvent` call
site in the whole recompiled codebase (grepping for the literal offset
`0X7030` across all files, not just the known functions) rather than
assuming: found `func_80098AFC` (`funcs_5.c:8613+`, right next to
`func_80098B2C`, the flag-setter round 47 already identified) is the only
place that calls `osSendMesg(0x80217030, ...)` anywhere in the ROM. Its
only caller is `func_800A140C` (`RecompiledFuncs/funcs_8.c:300+`), whose
only caller is `func_800A1290` -- the audio dispatcher thread that has
shown up "correctly idle, blocked in osRecvMesg" in *every* debugger dump
since round 47. Reading `func_800A1290` in full (`funcs_8.c:18+`) shows
it's a message dispatcher: it blocks on `osRecvMesg` for mq `0x80222930`,
then jumps through a 5-entry table keyed on `(msg - 0x29A)`; case 0
(msg == `0x29A`, the VI event value registered via `func_800A1150`'s
`osViSetEvent` call, round 48) calls exactly `func_800A140C` ->
`func_80098AFC` -> sends to `0x80217030`.

So the full chain is: ultramodern's VI thread enqueues an external message
(`0x29A`) for mq `0x80222930` -> `func_800A1290` receives it and dispatches
-> `func_800A140C` -> `func_80098AFC` -> `func_800988E8` finally unblocks.
Round 52's drain-then-priority-drop fix should make this flow end-to-end,
but `func_800A1290` still hasn't moved in any dump taken since. Rather than
guess further, added a throttled (~1/sec) live diagnostic directly in
`src/main/scheduler_workaround.cpp` (a real C++ file with direct access to
`ultramodern::is_game_started()` and raw `rdram`, no sign-extension pitfall
this time -- used plain `vram - 0x80000000` unsigned arithmetic instead of
replicating `MEM_W`'s macro by hand) that prints `is_game_started()` plus
mq `0x80222930`'s live `validCount`/`msgCount` on every call to
`btga_yield_via_priority_drop`, throttled so it doesn't flood. This will
show empirically whether the VI thread is even sending anything yet, or
whether messages are arriving but something else is preventing
`func_800A1290` specifically from ever being scheduled to consume them.
Verified: full `ninja BattleTanxGARecompiled` build succeeded end-to-end.
Not yet confirmed against a real run.

## 2026-09-28, round 52 (part 3): the first diagnostic read was garbage -- fixed a sign-extension bug in my own patch, and traced the real creator function

The round 52 part 2 diagnostic printed all-zero fields for the queue at
`0x80217030`, which looked like confirmation it was never initialized --
but before trusting that, traced its actual creator to rule out a race:
`func_800985A0` (`RecompiledFuncs/funcs_5.c:7683+`) calls
`osCreateMesgQueue(0x80217010, ...)`, then `osCreateMesgQueue(0x80217030,
...)` (exactly this queue), then `osCreateThread`+`osStartThread` targeting
entry point `0x800988E8` -- i.e. `func_800988E8` itself. Its sole caller,
`func_8009D270` (`RecompiledFuncs/funcs_6.c:12551`), calls it unconditionally
and synchronously, strictly *before* the already-confirmed-working
`func_800A1150` call later in the same straight-line function -- so by
construction the queue must already be initialized before this thread's
own recv could ever run. That contradiction meant the diagnostic itself was
suspect, not the queue.

Found the bug: `MEM_W`'s address math (`recomp.h`) requires its address
operand to be a *sign-extended* 64-bit KSEG0 address (upper 32 bits all 1s) --
every real call site gets this by assigning through the `S32()` macro into a
64-bit `gpr`, which sign-extends automatically in C. The diagnostic instead
passed the bare literal `0x80217030` directly, which C types as a positive
32-bit `unsigned int` that never gets sign-extended, so `MEM_W`'s internal
`- 0xFFFFFFFF80000000` subtraction landed roughly 4GB off from the real
queue and silently read unrelated (zeroed) memory. The "never initialized"
finding was an artifact of my own patch, not a real result.

**Fix:** route the address constant through `S32()` into a `gpr` local
first (`battletanxga.us.rev0.toml`, same hook site), exactly matching how
the generated code builds every other address. Verified: regenerated,
confirmed the fixed version lands correctly
(`RecompiledFuncs/funcs_5.c:8244-8264`), passed `clang -fsyntax-only`
clean, and a full `ninja BattleTanxGARecompiled` build succeeded end-to-end.
Still purely diagnostic -- waiting on the corrected printout from a real
run before drawing any conclusion about why this thread is actually stuck.

## 2026-09-28, round 52 (part 2): traced func_800988E8's stuck queue to a missing osCreateViManager implementation; added a one-shot diagnostic print to confirm before writing a fix

After the drain-then-priority-drop fix (round 52 part 1), the game still
hangs -- confirmed via debugger this is genuine progress-then-restall, not
a no-op: the active thread now visibly cycles between `func_80098B40` and
`func_800A1384` (both caught mid-`btga_yield_via_priority_drop`, not bare
spinning), but `func_800988E8` -- the thread that needs to run to actually
clear things -- remains frozen at its very first `osRecvMesg` (mq vram
`0x80217030`), completely unmoved across all of rounds 47-52.

Traced this queue's likely registration path by reading `func_800A1150`
(`RecompiledFuncs/funcs_7.c:11098+`, the function round 48 already
identified as doing all of this thread's startup registration) in full:
it creates an `OSMesgQueue` at vram `0x80222930`, then calls
`osCreateViManager(0xFE)` -- and `osCreateViManager_recomp`
(`librecomp/src/vi.cpp:13-15`) is a complete no-op, same as
`osCreatePiManager_recomp` (`pi.cpp:60-62`). Real libultra's VI/PI Manager
threads exist specifically to fan a single hardware event out to *multiple*
application-registered queues, since raw `osSetEventMesg`/`osViSetEvent`
only support one global consumer each (confirmed by reading
`ultramodern/src/events.cpp` in full: `vi_thread_func` only ever sends to
`events_context.vi`/`.ai`'s single registered queue, nothing else). If this
game relies on the Manager pattern to route ticks to `0x80217030` (a
separate, per-thread queue, distinct from `0x80222930`), it would never
receive anything now that the Manager is a stub -- which exactly matches
what's observed. (Ruled out PI DMA completion as a factor: `osPiStartDma`/
`osEPiStartDma`, `pi.cpp:312-344`, deliver directly to a queue passed
per-call via `do_dma`, entirely independent of the broken
`osSetEventMesg(OS_EVENT_PI, ...)` path, so that part is *not* broken.)

Rather than keep guessing from static analysis, added a one-shot diagnostic
(`battletanxga.us.rev0.toml`, `[[patches.hook]]` on `func_800988E8` at its
own entry, guarded by a `static` so it only ever prints once) that dumps
the real `OSMesgQueue` struct fields at `0x80217030` (`blocked_on_recv`,
`blocked_on_send`, `validCount`, `first`, `msgCount`, `msg`) to stdout the
first time this function runs -- before it hits the blocking recv. This
will confirm empirically whether the queue was ever initialized
(`osCreateMesgQueue`, i.e. `msgCount` nonzero) and whether anything has
ever been sent to it (`validCount` nonzero at any point), rather than
continuing to infer from source alone. Verified: regenerated via the local
`N64RecompCLI`, confirmed the patch landed at the very top of
`func_800988E8` (`RecompiledFuncs/funcs_5.c:8244-8263`, before the register
save even completes), and a full `ninja BattleTanxGARecompiled` build
succeeded end-to-end. Purely diagnostic -- no behavior change yet, pending
the printed values from a real run.

## 2026-09-28, round 52: found why round 50/51's fix still hangs -- it never drains the external-message queue that VI/AI event delivery depends on

Round 51's fix built and ran, but the game still hung (same `AppHangB1`).
Debugger dump this round: the previously-fixed thread is now back at
`func_80098B40`, but genuinely cycling through the yield each iteration
(caught mid-`osSetThreadPri` inside `btga_yield_via_priority_drop`, not a
bare unyielding spin) -- so the mechanism runs, but the flag it waits on
(vram `0x80229230`) still never clears. All other threads unchanged from
every prior round, and critically: `func_800988E8` (the thread rounds
47-48 identified as needing to run to clear that flag) is still parked at
the *exact same* `osRecvMesg` call (`RecompiledFuncs/funcs_5.c` line 8301)
it has been at since round 47 -- meaning it has made zero progress across
five straight rounds, regardless of what round 50/51 changed.

Root cause: read `ultramodern/src/mesgqueue.cpp` in full. `osSendMesg`
skips `do_send` (the function that actually writes into a target's
`OSMesgQueue` and moves a `blocked_on_recv` thread into the ready queue) for
any non-game thread and instead calls `enqueue_external_message`
(`mesgqueue.cpp:34-36`), which just pushes onto a completely separate
`external_messages` concurrent queue. Ultramodern's VI/AI event thread
(`events.cpp`) is exactly such a non-game thread. That external queue is
only ever drained -- and the message actually delivered to the real target
queue -- by a game thread calling `wait_for_external_message`/
`_timed` (`mesgqueue.cpp:53-68`), which is what round 49's original
`yield_self_1ms` did but round 50/51's `btga_yield_via_priority_drop`
*doesn't*: it only calls `osGetThreadPri`/`osSetThreadPri`, which merely
rescans the already-ready `running_queue` via `check_running_queue` --
it never touches `external_messages` at all. So `func_800988E8`'s VI/AI
message was very likely sitting in that queue the entire time, and nothing
in rounds 50-51's fix ever pulled it out to actually deliver it.

**Fix (`src/main/scheduler_workaround.cpp`):** `btga_yield_via_priority_drop`
now calls `yield_self_1ms` first (drains `external_messages`, delivering
any pending event message and moving its receiver into the ready queue,
plus its own strict-priority `check_running_queue`), and only then does the
priority-drop trick -- so a thread that just became ready from a drained
message also gets an actual handoff despite not being strictly
higher-priority than the poller. Both steps are necessary: round 49 proved
draining alone isn't enough (strict priority check), and rounds 50-51 proved
the priority drop alone isn't enough (nothing to drain the external queue).
No TOML/generated-code changes needed this round, just the shared helper.
Verified: full `ninja BattleTanxGARecompiled` rebuild succeeded end-to-end
with no errors. Not yet confirmed against a real run.

## 2026-09-28, round 51: round 50 confirmed working via debugger; found and fixed a second, structurally identical scheduler gap

Round 50's priority-drop fix genuinely resolved the `func_80098B40` spin --
confirmed via a fresh debugger dump: that thread's call stack no longer
shows `func_80098B40` at all. The same two threads remain correctly idle
(`func_800A1290` and `func_800977DC`/`func_800FF698`, both blocked in
`osRecvMesg` on their own queues, unchanged from before), one thread is
still normally parked after a self-directed `osSetThreadPri`
(`func_8009EE08`, same as every prior round), and `func_800988E8`'s thread
is still sitting at the exact same `osRecvMesg` (line 8301) it was at
before round 50 -- meaning it genuinely hasn't progressed yet, consistent
with it still waiting on a VI/AI message rather than on the flag round 50
fixed.

The game still hangs (same `AppHangB1`), but the *active* thread moved to a
new call site: `func_800A1384` (`RecompiledFuncs/funcs_8.c:206`), called via
`func_800BF80C` -> `func_8009D3A4` -> `func_8009EEA0` (same overall thread
as before). This is a different code shape from `func_80098B40`'s plain
`while (flag != 0) {}`, but the same underlying bug: it copies a 0x208-byte
struct from a fixed shared address (vram `0x80222930` -- the same "plain
data accessor" pointer round 46 identified next to the audio DMA callback
thread `func_800A1290`) into a stack buffer, then re-loops back to the copy
start if fields inside the just-copied data (offsets `0x1F4`/`0x1FC`)
haven't reached an expected value -- i.e. polling another thread's write via
a copy-and-recheck pattern instead of a plain `while`, with no OS call
inside it, so it never gives the scheduler a chance either. Exactly the
"not unique to this one spin site" risk round 48 flagged.

**Fix:** factored round 50's priority-drop logic out of the inline
`[[patches.hook]]` text into a real shared helper
(`src/main/scheduler_workaround.cpp`, `btga_yield_via_priority_drop`, plain
`extern "C"`) instead of duplicating it per site, since this is now used in
two places and will likely be needed again. Both `func_80098B40` and the
new `func_800A1384` site (`battletanxga.us.rev0.toml`, `before_vram =
0x800A1398` -- the outer loop's own re-entry label, so it runs every full
copy pass but not inside the bounded 32-iteration inner copy) now just
forward-declare and call it. Verified: regenerated via the local
`N64RecompCLI`, confirmed both call sites landed correctly in the generated
source, and a full `cmake -S . -B build && ninja BattleTanxGARecompiled`
succeeded end-to-end -- including linking the final executable, confirming
the new helper resolves correctly against `osGetThreadPri`/`osSetThreadPri`
across translation units. Not yet confirmed against a real run (still
pending the user's machine).

## 2026-09-28, round 50: round 49 confirmed insufficient via debugger -- real fix: drop the spinning thread's own priority to force the swap

Round 49's `yield_self_1ms` injection did not resolve the hang (user report:
"same sort of result as before"). Confirmed why by attaching the debugger to
`build-dbg\` (the Release `build\` exe shows no Call Stack symbols -- a
recurring gotcha in this session, always use `build-dbg\` for debugging) and
walking every Game N thread's call stack while hung:

- Three threads are correctly idle, blocked in `wait_for_resumed`/
  `Semaphore::wait()` after a normal `osRecvMesg` (`func_800A1290`,
  `func_800988E8` -- the same thread round 47/48 identified as the one that
  needs to run to clear the `0x80229230` flag, still blocked on its VI/AI
  message queue) or after a self-directed `osSetThreadPri` call inside
  `func_8009EE08` (which *did* correctly trigger a real swap-and-park --
  confirming `osSetThreadPri`'s priority-change-triggers-`check_running_queue`
  path genuinely works).
- One thread's stack has `func_80098B40` directly at the top with nothing
  above it (`func_8009EEA0` -> `func_8009D3A4` -> `func_8009D270` ->
  `func_80098B40`) -- proof it's still spinning: it already returned from
  the injected `yield_self_1ms()` call and is back in the busy-wait, exactly
  the failure mode round 49's entry flagged as a risk.

Root cause confirmed by reading the runtime directly: `check_running_queue`
(`ultramodern/src/scheduling.cpp:24`) only swaps when
`next_thread->priority > self->priority` (strictly greater). Real libultra's
`osYieldThread` -- which round-robins to an *equal*-or-higher-priority ready
thread, not just a strictly-higher one -- is entirely unimplemented in this
runtime fork: `librecomp/src/ultra_translation.cpp:31-34`'s
`osYieldThread_recomp` just `assert(false)`s with the real call commented
out, and `ultramodern::osYieldThread` (declared in `ultra64.h:272`) has no
definition anywhere in the tree. So `yield_self_1ms` alone can never hand
off to a same-or-lower-priority thread, which is exactly the situation here.

**Fix (`battletanxga.us.rev0.toml`, same `[[patches.hook]]` site,
`before_vram = 0x80098B40`):** replaced the `yield_self_1ms()` call with a
temporary self-priority drop using only public, already-proven-working
functions (`osGetThreadPri`/`osSetThreadPri`, both plain `extern` forward
declarations, no runtime/submodule edit needed): save the current priority,
set it to 0 (`osSetThreadPri(rdram, 0, 0)` -- `t_ == 0` means "self" per
`threads.cpp:309-311`), which triggers `check_running_queue` via the
priority-actually-changed path (`threads.cpp:314-322`) and makes the strict
`>` check trivially true for virtually any other ready thread, then restore
the saved priority once control returns. Verified: regenerated via the
locally-built `N64RecompCLI` in this sandbox, confirmed the patch text lands
correctly right after the loop's label (`RecompiledFuncs/funcs_6.c:7-14`,
wrapped in `{ }` same as round 49 for the label/declaration C rule), passed
a clean `clang -fsyntax-only`, and built the real `RecompiledFuncs` ninja
target end-to-end with zero errors (only pre-existing unrelated warnings).

**Not yet confirmed against a real run** (this sandbox has no GPU/display).
If this still doesn't resolve it, the next things to check: whether
`func_800988E8`'s thread is even in `running_queue` yet at all when
`func_80098B40`'s thread yields (if it hasn't been inserted there -- e.g.
still blocked on the VI/AI message itself rather than ready -- no priority
trick helps, and the real question becomes why the VI thread's message
hasn't reached it), and whether `thread_queue_insert`'s priority-based
ordering could still starve the now-lowered-priority spinning thread longer
than expected once it's the one waiting to be resumed.

## 2026-09-28, round 49: attempted fix for round 48's deadlock -- inject a scheduler-yield call into the spin loop via [[patches.hook]]

Round 48 identified two real paths forward; this is an attempt at the
scoped one (option 2), avoiding a shared-runtime change. Ultramodern
already has exactly the primitive needed:
`yield_self_1ms` (`ultramodern/src/scheduling.cpp:45-48`, `extern "C"`,
not exposed in a public header) waits briefly for an external message, then
calls `check_running_queue` to switch to a higher-priority ready thread if
one exists -- precisely the "give the scheduler a chance" operation the
bare `while (flag != 0) {}` in `func_80098B40` never does.

Added a `[[patches.hook]]` entry (`battletanxga.us.rev0.toml`) at
`func_80098B40`'s `before_vram = 0x80098B40` (the loop's own re-entry
label, so it runs every iteration including the first) that calls it:
```
{ extern void yield_self_1ms(uint8_t *rdram); yield_self_1ms(rdram); }
```
Wrapped in a compound statement because a label in C can't be directly
followed by a declaration pre-C23 (first attempt without the braces
compiled only via a clang extension, `-Wc23-extensions`; confirmed clean
under a real `-fsyntax-only` check once wrapped). Verified the patch
applies and the generated code is both syntactically correct and
positioned exactly where intended by regenerating with a locally-built
`N64RecompCLI` in this cloud sandbox (this session has the ROM staged
locally too, same as previous rounds) -- something previous rounds always
had to defer to the user's machine for.

**Not yet confirmed against a real run.** If `yield_self_1ms` only
switches when a strictly higher-priority thread is ready
(`check_running_queue`'s condition, `scheduling.cpp:24`), and the thread
that needs to clear the flag isn't higher-priority than this one, this
specific fix won't be enough on its own -- worth checking thread
priorities if this doesn't resolve it.

## 2026-09-28, round 48: root cause of round 47's hang found -- a real hardware-interrupt-dependent busy-wait is incompatible with ultramodern's purely-cooperative thread scheduler

Continued from round 47. Two more pieces confirmed the actual mechanism:

**The VI/AI event registration round 47 wondered about does happen.**
Traced `func_800A1150`'s only caller: it's called from inside
`func_8009D270` (`RecompiledFuncs/funcs_6.c:12616-12619`), on the exact
same thread (entry point `func_8009EEA0`) that later reaches the
`func_80098B40` spin, and *before* it gets there. `func_800A1150` itself
(`RecompiledFuncs/funcs_7.c:11098+`) calls `osSetEventMesg_recomp` three
times (message values `0x29B`/`0x29C`/`0x29E`) and `osViSetEvent_recomp`
once (message value `0x29A`) -- exactly the message range
`func_800988E8`'s dispatcher checks for. So VI/AI event registration is
not the blocker; it already happened.

**The real blocker: `func_80098B40` is a plain busy-wait with no yield,
and ultramodern's N64-thread scheduler has no preemption.** Checked
`ultramodern/src/timer.cpp` (the "Timer Thread" seen in every thread
dump): it only exists to service game-requested `osSetTimer`/`osStopTimer`
timers, not to time-slice between N64 threads. Cross-referencing every
`resume_thread_and_wait`/`run_next_thread_and_wait`/`wait_for_resumed`
call site confirms the cooperative model is entirely voluntary: an N64
thread only ever hands off control at specific recognized library calls
(`osRecvMesg`, `osSetThreadPri`, etc.). `func_80098B40` is a raw
`while (*(int32_t*)0x80229230 != 0) {}` loop (`RecompiledFuncs/funcs_6.c`)
-- it calls nothing recognized, so once its host thread becomes "the
active N64 thread," no other N64 thread (including whichever one is
supposed to write `0` to that address and let this one continue) can ever
become active again. This also cleanly explains the steady ~10% CPU
reported: one thread pegged at 100% on its own core on a multi-core
machine, not intermittent scheduling -- a genuine hard wait, not a slow
one.

On real N64 hardware this same busy-wait pattern works because the
SI/controller-read completion is delivered by an actual hardware
interrupt, which preempts whatever's running unconditionally, regardless
of whether the interrupted code "cooperates." Ultramodern's software
model has no equivalent for this: nothing here preempts a thread that
doesn't voluntarily yield. This is very likely not unique to this one spin
site -- any similar `while (mem_flag) {}` polling pattern elsewhere in the
recompiled code would hit the same wall.

**Not yet resolved; two real options, neither of which is a quick fix:**
1. Add genuine preemption to ultramodern's thread scheduler (e.g. a
   periodic forced-yield check), which is a runtime-level change affecting
   every N64Recomp project built on this fork, not something scoped to
   this project alone.
2. Find exactly which thread is supposed to write `0` to vram `0x80229230`
   (search for the second write site beyond `func_80098B2C`'s `sw $v0` at
   `funcs_5.c:8636` -- the clearing code around `funcs_5.c:8412`,
   vram `0x80098A00`, is inside `func_800988E8`, itself currently blocked
   on its own `osRecvMesg`) and understand precisely why *that* thread
   hasn't run since the lock was set -- if it turns out to be reachable
   from a thread that isn't itself downstream of the spin, a targeted
   `[[patches.hook]]` TOML patch inserting a yield check inside the spin
   loop's address range could resolve this one call site without touching
   the shared runtime, but confirming that requires more thread-dependency
   tracing than done so far.

## 2026-09-28, round 47: game now runs real multi-threaded N64 logic -- hangs waiting for VI/AI event registration that hasn't happened yet

With round 46's fix in, the missing-function crashes stopped entirely.
Clicking "Play" now runs the game far enough to spawn multiple real N64
`osCreateThread` threads (seen in the debugger as "Game 1"/"Game 2"/
"Game 3" x2/"Game 5" -- the `t->id`-based naming from `get_game_thread_name`
in `main.cpp`) and hang instead of crash, with the whole process sitting at
a steady ~10% CPU.

Diagnosed by attaching the debugger, Break All, and walking every non-pool
thread's call stack (same technique used throughout this session):

- Two threads are legitimately idle, correctly blocked in `osRecvMesg`
  inside `func_800A1290` (round 46's split -- confirmed to be the audio
  driver's `__CallBackDmaNew`-adjacent worker thread, its own entry point)
  and `func_800988E8` (round 45's split), each waiting on their own message
  queue. Nothing wrong with these on their own -- they're supposed to sit
  idle until something sends them a message.
- One thread (entry point `func_8009EEA0`, round 39's split) is the one
  actually consuming CPU: it's spinning in a tight busy-wait loop,
  `func_80098B40` (`RecompiledFuncs/funcs_6.c`), on a flag at vram
  `0x80229230` (`while (*(int32_t*)0x80229230 != 0) {}`). That flag is set
  by `func_80098B2C` (called from 4 sites across the recompiled game code)
  and is supposed to be cleared after `osContGetReadData` (`vram
  0x80103254`, a real libultra function, correctly identified by name in
  `syms.toml`) completes -- i.e. this is a mutex protecting a synchronous
  controller-read, not something that should ever spin for long.

Traced the likely root cause one level further: `func_800988E8`'s own main
loop (`RecompiledFuncs/funcs_5.c:8244+`) starts by blocking on *two*
sequential `osRecvMesg` calls (queues at vram `0x80217030` and
`0x80217010`) before it ever reaches the controller-read/lock-clear code
further down -- and this thread is the one currently sitting in the first
of those two `osRecvMesg` calls. Those two queues are almost certainly the
game's own VI (frame tick) and AI (audio) event queues. Ultramodern's VI
thread (`ultramodern/src/events.cpp` `vi_thread_func`, lines 236-255) only
sends VI/AI messages once `ultramodern::is_game_started()` is true (which
it is, confirmed via `recomp::start_game()`/`game_status`) *and* the
target `OSMesgQueue` has actually been registered via `osSetEventMesg`/
`osViSetEvent` (`events.cpp:149-177`, both correctly implemented as
native functions here) -- so if the game's own startup code hasn't yet
called those to register its VI/AI queues, this thread will wait forever,
exactly matching what's observed.

**Not yet resolved.** The open question is *why* that registration hasn't
happened -- almost certainly because whichever game thread is supposed to
call `osSetEventMesg`/`osViSetEvent` hasn't been scheduled yet in the
cooperative (single-thread-active-at-a-time) emulated threading model,
possibly entangled with the controller-read spinlock above. This is
qualitatively different from every fix in rounds 39-46: those were
concrete, one-shot infrastructure/decompilation bugs found by following a
crash address to its exact cause; this needs mapping out this specific
game's own multi-thread startup order (which thread runs first, what each
one is blocked on, and why the registration thread either hasn't run or
silently failed) -- open-ended reverse engineering, not a quick fix.

Next steps for whoever picks this up:
1. Find where in the recompiled code `osSetEventMesg`/`osViSetEvent` are
   actually called from (search `RecompiledFuncs/*.c` for
   `osSetEventMesg_recomp`/`osViSetEvent_recomp` call sites), and trace
   backwards to find which thread/function is supposed to reach that call
   and why it hasn't yet.
2. Consider whether the controller-read spinlock (`func_80098B2C`/
   `func_80098B40`) is itself blocking that registration (e.g. if the
   registering code is gated behind the same lock, or scheduled after it).
3. Worth checking `ultramodern::run_next_thread_and_wait`/the cooperative
   scheduler's thread-priority ordering (several `osSetThreadPri` calls
   were seen in these same call stacks) in case a priority-ordering bug is
   preventing the right thread from ever getting scheduled.

## 2026-09-28, round 46: sixth confirmed merged-function boundary

Same bug class as rounds 39/41/42/44/45, found via the next runtime crash
address (`0x800A1290`) after round 45's fix. `__CallBackDmaNew` (declared
size `0xcc`) is really two functions: itself, a tiny 4-instruction
trampoline (`lui/addiu/jr/nop`, real size `0x10`) that returns some other
constant data pointer (`0x80222930`, not code -- just a plain accessor,
not a function-pointer-table entry like some of the earlier trampolines
found), and a separate jump-table dispatcher function right after it at
`0x800A1290` (real size `0xbc`, named `func_800A1290` -- no known original
symbol) ending exactly at the existing `func_800A134C` boundary.
`0x10 + 0xbc = 0xcc`, matching the original total exactly.

## 2026-09-28, round 45: fifth confirmed merged-function boundary

Same bug class as rounds 39/41/42/44, found via the next runtime crash
address (`0x800988E8`) after round 44's fix. `func_800985A0` (declared size
`0x55c`) disassembles to two complete functions back to back --
`func_800985A0` (`0x348`) and `func_800988E8` (`0x214`, the missing
address) -- ending exactly at the original declared boundary.
`0x348 + 0x214 = 0x55c`, matching the original total exactly.

## 2026-09-28, round 44: fourth confirmed merged-function boundary

Same bug class as rounds 39/41/42, found via the next runtime crash address
(`0x80097794`) after round 43's entrypoint sign-extension fix got past
`do_rom_read` and into real gameplay code. `func_800976AC` (declared size
`0x260`) disassembles to four complete functions back to back --
`func_800976AC` (`0xe8`), `func_80097794` (`0x48`, the missing address),
`func_800977DC` (`0x68`), and `func_80097844` (`0xc8`) -- ending exactly at
the original declared boundary with no leftover padding.
`0xe8+0x48+0x68+0xc8 = 0x260`, matching the original total exactly.

## 2026-09-28, round 43: entrypoint_address wasn't sign-extended -- crashed on the very first RDRAM write in do_rom_read(), immediately after the game actually started

With rounds 39-42 clearing every startup/render/lookup-table bug, clicking
"Play" after loading the ROM finally reached real game-boot code -- and hit
a new crash immediately: access violation inside `recomp::do_rom_read`
(`librecomp/src/pi.cpp:72`, `MEM_B(i, ram_address) = *rom_addr;`), on the
very first loop iteration (`i=0`). This call happens inside `init()`
(`recomp.cpp:494-502`), which runs once per game boot, well before
`recomp_entrypoint` (the actual recompiled game code) is ever reached --
so this is a distinct code path from anything exercised so far, not a
regression in previously-working code.

Locals at the crash: `ram_address` (the entrypoint address passed through
from `GameEntry::entrypoint_address`) showed as decimal `2147946496`, i.e.
hex `0x80071000` -- correct in *value*, but zero-extended
(`0x0000000080071000` as the actual 64-bit `gpr` bit pattern) rather than
sign-extended (`0xFFFFFFFF80071000`). `rom_addr` and `rdram` both looked
individually valid (non-null, plausible contents), which is what pointed
at the address *computation* rather than either raw pointer.

Root cause: `MEM_B`/`MEM_W`/`MEM_H` (`N64Recomp/include/recomp.h:95-108`)
compute `rdram + (((reg + offset) ^ N) - 0xFFFFFFFF80000000)` -- that
constant is the KSEG0 base (`0x80000000`) in its *sign-extended* 64-bit
form, matching real MIPS64: a 32-bit value loaded into a 64-bit register is
always sign-extended, so every register value these macros are normally
fed with with is already in `0xFFFFFFFF80xxxxxx` form. `entrypoint_address`
is declared `gpr` (`librecomp/include/librecomp/game.hpp:34`, a `uint64_t`
typedef) but this project's `main.cpp` set it from a plain
`0x80071000` literal, which the compiler zero-extends on implicit
conversion to `uint64_t` (`0x0000000080071000`), not sign-extends. Feeding
that zero-extended form into the macro's subtraction computes an offset
~4GB too large (`0x0000000080071000 - 0xFFFFFFFF80000000` wraps to
`0x0000000100071003` after the `^3` and subtraction, not the intended
`0x71000`), landing far outside the actual RDRAM allocation and segfaulting
on the very first byte write.

N64Recomp's own generator already produces the fix for this, just never
used: `RecompiledFuncs/lookup.cpp`'s auto-generated
`get_entrypoint_address()` returns `(gpr)(int32_t)0x80071000u` -- the cast
through `int32_t` (a signed type) before converting to `gpr` forces sign
extension. Confirmed this is exactly BanjoRecomp's own pattern too
(`src/main/main.cpp`: `.entrypoint_address = get_entrypoint_address()`).
This project's `main.cpp` never called that generated function at all,
just hardcoded the raw literal.

Fixed with the same cast applied inline in `main.cpp`'s
`supported_games` entry (`.entrypoint_address = (gpr)(int32_t)0x80071000u`)
rather than depending on the generated `get_entrypoint_address()` directly,
since that function only exists once `RecompiledFuncs/` has real content --
depending on it directly would break the project's existing
"builds fine without the ROM yet" placeholder path (same reasoning as the
`BTGA_HAS_RECOMPILED_FUNCS` guard added in round 40 for
`register_overlays.cpp`).

**Not yet confirmed against a real run.**

## 2026-09-28, round 42: third confirmed merged-function boundary

Same bug class as rounds 39/41, found via the next runtime crash address
(`0x800FF698`) after round 41's fix. `func_800FF560` (declared size
`0x2c0`) disassembles to two complete functions back to back --
`func_800FF560` (real size `0x138`) and `func_800FF698` (real size
`0x17c`) -- followed by `0xc` bytes of zero-word padding already correctly
excluded by the original boundary (the next declared function,
`func_800FF820`, already started at the right place). `0x138 + 0x17c + 0xc
= 0x2c0`, matching the original total exactly.

## 2026-09-28, round 41: second confirmed merged-function boundary, found once register_overlays() actually started working -- and a systematic scan attempt that didn't pan out

Round 40's `register_overlays()` fix worked -- confirmed by a completely
different crash address (`0x800FF1A4`, not `0x8009EE08`) on the very next
run, meaning the lookup table is genuinely live now. Same bug class as
round 39: `func_800FF0D4` (declared size `0x148`) disassembles to three
functions back to back -- `func_800FF0D4` (real size `0xd0`), a tiny
3-instruction trampoline at `func_800FF1A4` (size `0xc`, just
`lui $v0, HI / jr $ra / addiu $v0, $v0, LO` -- computes a constant address
into `$v0`, exactly the shape of a jump-table/function-pointer-table
entry, consistent with being reached only by an indirect call) and
`func_800FF1B0` (size `0x6c`), matching the original total exactly
(`0xd0 + 0xc + 0x6c = 0x148`).

Tried writing a systematic scanner (`scan_merged_funcs.py`, not checked in)
to find more of these across all 1304 declared functions at once rather
than one crash at a time: flag any function containing a `jr $ra` +
delay-slot pair followed by what looks like another function's own
prologue (`addiu $sp, $sp, -N`) before the declared end. Produced 313
candidates out of 1304 functions -- far too high a rate to be trustworthy;
almost certainly mostly false positives from inline jump-table data whose
raw words coincidentally decode as a matching instruction pattern. Both
confirmed splits so far were found by following the actual runtime crash
address as ground truth, not by static heuristic guessing, so abandoned
the batch approach and went back to fixing these reactively as the user
hits them -- slower per-instance but far more reliable, and the process
itself (disassemble the declared range, find the real `jr $ra`/prologue
boundaries, split the `syms.toml` entry, regenerate, rebuild) is now fast
and well-practiced.

## 2026-09-28, round 40: round 39's fix didn't actually take -- recomp::overlays::register_overlays() was never called at all, so the function lookup table was never wired up in the first place

Round 39's `syms.toml` split was correct (confirmed: regenerating produced
`func_8009EE08` with the right offset/size in
`RecompiledFuncs/recomp_overlays.inl`), but the exact same
`"Failed to find function at 0x8009EE08"` error persisted anyway, even
against a freshly-deleted-and-rebuilt exe. Root cause was one level up:
`recomp::overlays::register_overlays()` (`librecomp/src/overlays.cpp`) --
which populates the `func_map` that `get_function()` searches -- was never
called anywhere in this project at all. Confirmed by grepping the entire
repo for the call and finding only the declaration/definition in the
library itself.

N64Recomp generates `RecompiledFuncs/recomp_overlays.inl` (a `static
SectionTableEntry section_table[]` plus per-section function/reloc arrays)
on every run, but that file is meant to be `#include`d and wired up by the
*game project's own code* -- N64Recomp itself never does this, and this
project never had that glue. It mostly didn't matter: N64Recomp resolves
direct `jal` calls into direct C function calls at recompile time, so only
genuinely *indirect* calls (function pointers, jump tables) ever needed the
runtime `func_map` lookup at all -- and this is apparently the first (or
one of very few) indirect calls the game makes, which is why everything up
to this point ran fine despite the lookup table being permanently empty.

Confirmed via `BanjoRecomp` (github.com/BanjoRecomp/BanjoRecomp, same
toolchain) that this glue is expected to be hand-written per-project: its
`src/main/register_overlays.cpp` `#include`s its own generated
`recomp_overlays.inl` and calls `register_overlays()` with the resulting
`section_table`/`num_sections`/`overlay_sections_by_index` symbols, called
from `main()` before `recomp::start()`.

Added the same pattern here: `src/main/register_overlays.cpp` (declares
`void register_btga_overlays()`, `#include`s
`../../RecompiledFuncs/recomp_overlays.inl`, calls
`recomp::overlays::register_overlays(...)`), called from `main()` before
anything else. Since `recomp_overlays.inl` doesn't exist on a fresh clone
before the ROM/N64Recomp step (same as the rest of `RecompiledFuncs/`),
gated the real implementation behind a new `BTGA_HAS_RECOMPILED_FUNCS`
compile definition (`CMakeLists.txt`, set when
`RecompiledFuncs/recomp_overlays.inl` exists at configure time) with a
no-op fallback, so the existing "builds fine without the ROM yet" placeholder
path still works.

Also found and fixed, same debugging session: the "RT64 Idle" GPU
power-throttling-prevention thread
(`lib/rt64/src/hle/rt64_workload_queue.cpp:1179`, `WorkloadQueue::
idleThreadLoop`) crashed with an access violation deep inside
`amdxc64.dll`'s driver code specifically on the user's AMD Radeon RX 5700 XT
(RDNA1) -- not covered by RT64's existing AMD driver workaround table in
`rt64_application.cpp`, which only handles RDNA3/RDNA4-era cards. It's
explicitly an optional feature (its own comment: "not required if the
driver is configured to be at the Max Performance power state"), so
disabled it via a one-line local edit to `set_application_user_config`
(`RecompFrontend/recompui/src/renderer/rt64_render_context.cpp`,
`application->userConfig.idleWorkActive = false;`) rather than debugging
the driver crash itself. This is a submodule edit and can't be pushed
through this repo's normal git flow (`RecompFrontend` is a real git
submodule pointing at N64Recomp's own upstream repo) -- it needs to be
reapplied locally after any fresh clone/submodule reset until a better
place for it is found (a project-level patch-on-configure step, or
upstreaming a fix to RT64's own AMD workaround table).

**Not yet confirmed fixed against a real run** -- both changes need a
rebuild and test on the user's machine.

## 2026-09-28, round 39: first real function-boundary bug found and fixed -- func_8009ED9C was actually three separate functions merged into one

With rounds 37-38's fixes in, the game finally boots, opens a responsive
window, loads the user's ROM, and starts executing real recompiled N64 code
-- reaching, for the first time in this project's history, an honest
reverse-engineering-content crash instead of an infrastructure one:
`"Failed to find function at 0x8009EE08"` (`librecomp/src/overlays.cpp:364-372`,
`get_function`'s deliberate `assert(false); std::exit(EXIT_FAILURE);` path
for an indirect call/jump target with no matching entry in `func_map`).

`0x8009EE08` isn't a gap between declared functions -- it falls *inside*
the declared range of `func_8009ED9C` (`BattleTanxGASyms/battletanxga.us.rev0.syms.toml`,
vram `0x8009ed9c`, declared size `0x13c`, i.e. `0x8009ed9c`-`0x8009eed8`).
Disassembled the whole range by hand with `tools/mini_mips_disasm.py`
(rom offset = vram - `0x80070000`, per `tools/splat.yaml`'s documented
mapping) against the ROM staged locally in this sandbox
(`BattleTanx Global Assault (USA).z64`, gitignored, never committed).

The disassembly shows three complete, independent functions back to back,
not one function with internal control flow:
- `0x8009ed9c`-`0x8009ee04`: standard prologue (`addiu $sp,$sp,-0x28` /
  `sw $ra,...`) through its own `jr $ra`/`nop` epilogue at `0x8009ee00`/
  `0x8009ee04`. Real size `0x6c`.
- `0x8009ee08`-`0x8009ee9c`: another standalone prologue immediately after,
  own epilogue at `0x8009ee98`/`0x8009ee9c`. Real size `0x98`. This is the
  one the game calls indirectly and N64Recomp couldn't resolve, since only
  `0x8009ed9c` was a declared function entry.
- `0x8009eea0`-`0x8009eed4`: third standalone prologue/epilogue pair. Real
  size `0x38`.
- `0x8009eed8`-`0x8009eee0`: 8 bytes of non-code (decodes as garbage/data,
  e.g. `.word 0x4D504149`), matching the existing `func_8009EEE0` entry's
  own start -- this padding was already correctly excluded by the original
  boundary, which is why the total (`0x6c + 0x98 + 0x38 = 0x13c`) matches
  the original declared size exactly. Nothing was gained or lost; the
  original pass just found the right *outer* boundary and missed the two
  real splits inside it.

This is a concrete instance of the "sizes are still mostly gap-derived...
rather than checked one-by-one" caveat `PROGRESS.md` item 3 already flagged
as an open risk. Fixed by splitting the one `syms.toml` entry into three
(`func_8009ED9C` size `0x6c`, `func_8009EE08` size `0x98`, `func_8009EEA0`
size `0x38`).

**Not yet regenerated/rebuilt or confirmed fixed** -- this requires
re-running `N64RecompCLI` (`BUILDING.md` step 4) to regenerate
`RecompiledFuncs/*.c` from the corrected symbols, a CMake reconfigure
(`file(GLOB ...)` is configure-time-only, per earlier rounds), and a
rebuild, all on the user's Windows machine. There are almost certainly more
of these elsewhere in the 1288-entry symbol table -- this was one found by
following the exact runtime crash address, not a systematic sweep.

## 2026-09-28, round 38: window opened but was permanently "(Not Responding)" -- update_gfx was reading input state, not pumping SDL/Win32 events

With round 37's crash fixed, the game window opened for the first time ever
but Windows immediately marked it "(Not Responding)" and it never rendered
anything, despite the process clearly still running (non-zero, moving CPU
usage; nothing hung at the OS level).

Root cause: `update_gfx` (`src/main/main.cpp`, the
`ultramodern::gfx_callbacks_t::update_gfx` callback, invoked every
iteration of `recomp::start`'s main loop) was calling
`recompinput::poll_inputs()`. That function
(`RecompFrontend/recompinput/src/input_state.cpp:34`) only reads
*already-buffered* SDL state (`SDL_GetKeyboardState`, controller state,
mouse deltas) -- it never calls `SDL_PollEvent`, so the window's Win32
message queue was never being serviced at all, which is exactly what makes
Windows mark a window unresponsive regardless of whether the app is
otherwise looping fine.

Found by comparing against `BanjoRecomp` (github.com/BanjoRecomp/BanjoRecomp,
same author as N64Recomp itself, same RecompFrontend/N64ModernRuntime/RT64
stack) at the user's suggestion -- its own `update_gfx` calls
`recompinput::handle_events()` instead, which does call `SDL_PollEvent` in
a loop (`RecompFrontend/recompinput/src/input_events.cpp:249-253`).
`poll_inputs()` is already correctly wired elsewhere as
`ultramodern::input::callbacks_t::poll_input` and doesn't need to also run
from `update_gfx`. Fixed by switching `update_gfx` to call
`handle_events()` instead, matching BanjoRecomp exactly. Confirmed fixed:
the window became interactive immediately after (mouse hover/highlight and
clicks started working, including opening a native file-picker dialog for
ROM selection).

## 2026-09-28, round 37: the actual root cause of the whole-startup crash -- missing recompui::config::finalize() call, found by diffing against BanjoRecomp

Round 36 ended with the theory that a clean `Release` rebuild had fixed the
"cannot use 'throw' with exceptions disabled" build failures; it hadn't
resolved the real symptom, which turned out to be a separate runtime crash
entirely, and took a long debugging session (checkpoint-instrumented
startup logging in `main.cpp`, a `std::set_terminate` handler to surface
otherwise-lost exception messages, and eventually live debugger sessions
under `devenv /debugexe` with `RelWithDebInfo`/`Debug` builds) to actually
pin down.

The exe reliably crashed inside `RT64::Application::setup()` ->
`UIState::create_menus()` -> `recompui::config::init_modal()`
(`RecompFrontend/recompui/src/config/ui_config.cpp:138-145`), which throws
`"Config modal has already been initialized."` if `config_modal` (a
file-scope static, legitimately assignable only once, from inside this
exact function) is already non-null. Breakpoint-and-count confirmed
`init_modal()` is entered exactly once before the crash -- `config_modal`
was already non-null on its *first* call, which is inconsistent with any
normal double-invocation theory. In `Release` builds this same underlying
issue surfaced as a raw, uncatchable `0xC0000409` fail-fast in
`ucrtbase.dll` instead of a catchable C++ exception (same root cause,
different manifestation depending on build-specific memory/heap layout,
which is what made this so hard to pin down purely from stack traces and
crash offsets -- the `ucrtbase.dll` offset that kept recurring across many
unrelated bugs today turned out to just be the CRT's generic internal
abort-family entry point, not a fingerprint of one specific issue).

Root cause, found by cloning and reading `BanjoRecomp`
(github.com/BanjoRecomp/BanjoRecomp) at the user's suggestion -- another
project on this exact same toolchain. Its `main()`
(`src/main/main.cpp:745`) always calls `banjo::init_config()`
(`src/game/config.cpp:248-277`) before `recomp::start()`, which creates
several config tabs and then calls `recompui::config::finalize()`. This
project's `main.cpp` never called `finalize()` (or created any config
tabs) at all. `finalize()`'s own doc comment
(`RecompFrontend/recompui/include/recompui/config.h:90,129-131`) says it
"loads the config from disk" and "must be called after all tabs have been
created" -- skipping it left the config system in a state `init_modal()`
didn't expect.

Fixed by adding the missing call in `src/main/main.cpp`, before
`recomp::start()`: `recompui::config::create_general_tab()`,
`create_graphics_tab()`, `create_controls_tab()`, `create_sound_tab()`,
`create_mods_tab()` (the library's own prefab tabs, no game-specific
options exist yet per `PROGRESS.md` item 8), then `finalize()`. Confirmed
fixed: the startup crash is gone and the game reaches `create_render_context`
successfully.

## 2026-09-28, round 36: round 35's placeholder was too empty -- comment-only RCSS parses as failure, not success, crashing the same unguarded dereference from the other side

The user hit a `RelWithDebInfo` build regression while chasing a symbolized
stack trace for round 35's fix (several files -- rabbitizer, rmlui_debugger,
N64Recomp/cgenerator.cpp -- failed with "cannot use 'throw' with exceptions
disabled" under that build type specifically; not investigated further,
since it's an unrelated build-type quirk, not the actual bug). Went back to
`Release`, which doesn't have this problem, and later did a full clean
`build/` wipe to rule out object-file inconsistency from having switched
build types mid-stream on the same build directory.

With that clean Release build, the crash after "Loaded font face
'LatoLatin'..." changed from round 35's `std::length_error` to a genuine
access violation (`0xC0000005`, reading address `0x8` -- a null-pointer-plus-
small-offset pattern). Root cause, one call further into the same code path:
`Rml::Factory::InstanceStyleSheetStream` (`.../RmlUi/Source/Core/Factory.cpp:572-580`)
returns `nullptr` when parsing fails, and `init_styling`
(`ui_context.cpp:249`) dereferences that return value directly --
`MergeStyleSheetContainer(*Rml::Factory::InstanceStyleSheetStream(...))` --
with no null check. Same missing-defensive-check bug class as round 35's
`resize(tellg())` issue, in the very next line of the same function.

Why parsing failed: round 35's placeholder `assets/recomp.rcss` was
comment-only, and RmlUi's `StyleSheetParser::Parse`
(`StyleSheetParser.cpp:758`) returns `!style_sheets.empty()` -- a stylesheet
that never contained an actual rule block (only a `/* ... */` comment)
produces an empty `style_sheets` list, which counts as a parse *failure*,
not an empty-but-valid success. A truly empty or comment-only RCSS file is
not a safe placeholder here, contrary to what round 35 assumed.

Fixed by adding one trivial real rule (`body {}`) to `assets/recomp.rcss`,
which is enough for the parser to close out a non-empty stylesheet and
return `true`, avoiding the null dereference. Not yet confirmed against an
actual run.

## 2026-09-28, round 35: same story, next asset -- missing recomp.rcss crashes with std::length_error via an unguarded resize(tellg())

Round 34's font fix got past the `std::runtime_error`, but immediately hit
a new, different unhandled exception -- `std::length_error` -- right after
`UIState`'s constructor finished (confirmed by the console output: the
crash now comes right after "Loaded font face 'LatoLatin'..."). Visual
Studio's debugger never actually produced a symbolized call stack for this
one despite multiple attempts at a `RelWithDebInfo` rebuild (kept resolving
to "Module was built without symbols" for `BattleTanxGARecompiled.exe`, and
even a build that visibly reconfigured with symbols didn't get devenv to
load them) -- not worth chasing further, since reading the source directly
from the last known-good point (right after `UIState`'s constructor) found
the real bug first anyway.

`create_menus()` (called immediately after `UIState` is constructed, per
`ui_state.cpp`) starts with
`recompui::init_styling(recompui::file::get_asset_path("recomp.rcss"))`.
`init_styling` (`lib/RecompFrontend/recompui/src/core/ui_context.cpp:238-241`):

```cpp
std::ifstream style_stream{rcss_file};
style_stream.seekg(0, std::ios::end);
style.resize(style_stream.tellg());
style_stream.seekg(0, std::ios::beg);
```

`assets/recomp.rcss` doesn't exist in this project either (same missing-
asset class as round 34's fonts). `std::ifstream` doesn't throw on a
missing file by default -- it just opens in a failed state. `seekg` on a
failed stream is a no-op, and `tellg()` on a failed stream returns
`streampos(-1)` per the standard. That `-1` gets passed straight into
`std::string::resize()`, which takes an unsigned `size_t` -- so `-1`
becomes `SIZE_MAX`, and `resize(SIZE_MAX)` throws exactly
`std::length_error`. This is a real, reproducible bug in recompui's own
`init_styling` (no existence check, no `std::ifstream::failbit` handling),
not anything specific to this project or to Windows -- it would hit any
recompui-based project that doesn't ship this exact file. Not patching the
vendored submodule for it, consistent with this project's existing
practice (e.g. the cstdint/RmlUi PCH fix in `CMakeLists.txt` was done from
this project's side rather than editing the submodule) -- the missing
input is what's actually ours to fix.

Fixed the same way as round 34: supplied the missing asset rather than
patching the library. Added `assets/recomp.rcss` as an empty placeholder
(with a comment explaining why it exists and pointing back here) -- an
empty stylesheet is valid RCSS and merges cleanly with recompui's own base
styling via `MergeStyleSheetContainer`, so this doesn't silently break
anything, it just means this game has no styling on top of recompui's
defaults yet (unsurprising, since no UI assets have been extracted from
the ROM at all).

Not yet confirmed against an actual run. If this clears the crash, the
next real signal is still the same one round 34 was waiting on: does an
actual launcher menu render and respond to input.

## 2026-09-28, round 34: found the black-window crash -- the long-flagged missing-font gap, hit for the first time now that a real display exists

Got a real crash location via Visual Studio's debugger (`devenv.exe
/debugexe build\BattleTanxGARecompiled.exe`), since the exe links
`/SUBSYSTEM:WINDOWS` and produces no visible console output at all even
when run from a terminal: an unhandled `std::runtime_error`, thrown about a
second after launch, right after two "Failed to load font face ...
could not open file" log lines for `assets\NotoEmoji-Regular.ttf` and
`assets\promptfont/promptfont.ttf`.

Traced to `lib/RecompFrontend/recompui/src/base/ui_state.cpp:263-265`:
`UIState`'s constructor throws `std::runtime_error("No primary font was
registered with recompui::register_primary_font")` if
`recompui::register_primary_font(...)` was never called before
`recomp::start()`. It never was -- `src/main/main.cpp` has had this
exact line commented out with a TODO since round 23, and the file-level
comment has said so explicitly the whole time ("No font is registered...
The launcher menu will very likely be visually broken until then"). This
isn't a Windows bug, a regression, or anything round 25-33's toolchain
fixes touched -- `UIState`'s constructor runs as part of window/renderer
creation, which is the exact point every single earlier run in this
session (the display-less cloud sandbox) already failed at for unrelated
reasons (no GPU). This is genuinely the first time this line has ever
executed, on any platform, in this project's history -- round 33's black
window *was* the missing-font gap turning from "visually broken" (the old,
too-optimistic prediction) into "hard crash" the moment there was finally
a real window for it to matter in.

Fixed as a bootstrap placeholder, not final game UI work: copied
`LatoLatin-Regular.ttf` and `NotoEmoji-Regular.ttf` (both already vendored
under `lib/RecompFrontend/recompui/lib/RmlUi/Samples/assets/`, SIL Open
Font License 1.1) into this project's own `assets/` directory, alongside
their license text (`assets/FONT_LICENSE.txt`, required by OFL's
attribution terms), and uncommented/filled in the
`recompui::register_primary_font("LatoLatin-Regular.ttf", "Lato")` call
`main.cpp` already had a slot for. `assets/promptfont/promptfont.ttf` (a
controller-button icon font) is still missing and will still log its
"could not open file" warning -- that one was always tolerated gracefully
(only the *primary* font is a hard requirement) and isn't part of this fix.

Not yet confirmed against an actual run -- this needs only a rebuild (no
CMake reconfigure: `main.cpp` is already a tracked source, and asset files
aren't part of any glob), not a full pipeline redo. If this clears the
crash, the real next signal is whether a launcher menu actually renders
and is interactive -- the first opportunity in this project's history to
find out.

## 2026-09-28, round 33: first successful Windows build and run, ever -- BattleTanxGARecompiled.exe launches, shows a black window instead of a crash

After round 32's `N64RecompCLI` target fix and one more full reconfigure
(needed because the `build/` directory that finally linked successfully had
been configured *before* `RecompiledFuncs/` was regenerated with real
content -- CMake's `file(GLOB ...)` is configure-time-only, so the stale
empty-placeholder result was still in effect until a fresh `cmake -S . -B
build` re-ran the glob against the now-populated directory), the user got a
real `BattleTanxGARecompiled.exe`, ran it, and it launched: a window opened
instead of crashing or failing to start. This is the very first time this
project has run on an actual display anywhere -- everything through round
32 was validated only up to "fails cleanly at window/renderer creation" in
this session's own display-less cloud sandbox.

The window shows solid black rather than a launcher menu or the game.
Investigating next: whether this is the known RSP microcode gap
(PROGRESS.md item 6 -- `get_rsp_microcode` in `src/main/main.cpp` returns
`nullptr` unconditionally, so nothing this ROM's own display lists reference
is recognized, though RT64 ships generic F3D-family GBI fallback walkers
that may or may not cover this game without it) versus something more basic
failing in the recompui/RmlUi launcher UI itself (which should render
independently of any in-game RSP work). Asked the user whether the black
window persists (renderer running, nothing drawn) or exits/crashes shortly
after, and whether any console/diagnostic text is visible anywhere, before
narrowing further -- `BattleTanxGARecompiled.exe` links with
`/SUBSYSTEM:WINDOWS` (see the round-27-33 link commands), so this may be a
genuinely silent failure with no stderr visible at all regardless of cause,
which would itself need addressing before this is debuggable further from
the outside.

## 2026-09-28, round 32: real BUILDING.md bug, unrelated to Windows -- step 4 was building the wrong CMake target this whole time

With the x64 shell finally sorted (round 31), the Windows build got all the
way to the final `BattleTanxGARecompiled.exe` link and failed on exactly
one missing symbol: `recomp_entrypoint`. Traced it to `RecompiledFuncs/`
being empty on the user's machine -- this repo's own `CMakeLists.txt` has a
deliberate placeholder fallback for that (`file(GLOB ...)` finds nothing,
so it silently substitutes an empty `.c` file so the rest of the project
still configures on a fresh clone). That meant step 4 -- actually running
`N64Recomp.exe battletanxga.us.rev0.toml` to generate the recompiled game
code -- had never completed on this machine.

Tracing that down surfaced a real, standing bug in `BUILDING.md` itself,
present on **both** platforms, not a Windows-specific issue: step 4's
`cmake --build ... --target N64Recomp` builds the wrong CMake target.
`lib/N64ModernRuntime/N64Recomp/CMakeLists.txt` defines the actual CLI tool
as `add_executable(N64RecompCLI)` (line 117), which links against a
separate static library also confusingly named `N64Recomp`
(`add_library(N64Recomp ...)` elsewhere in that file -- also visible
directly in the main project's own final link command, as
`N64Recomp.lib` alongside `LiveRecomp.lib`/`SymbolLists.lib`). The CLI
executable gets its user-facing filename via
`set_target_properties(N64RecompCLI PROPERTIES OUTPUT_NAME N64Recomp)`
(line 129) -- so the *file* is correctly named `N64Recomp`/`N64Recomp.exe`,
but the *CMake target* you have to ask Ninja to build is `N64RecompCLI`.
Building `--target N64Recomp` instead silently builds only the static
library and stops -- no error, just the wrong, much smaller output, which
is exactly what the user's pasted log showed ("Linking CXX static library
N64Recomp.lib", 49/49, done -- no `.exe` anywhere).

This was wrong in `BUILDING.md` since it was first written (round 24-ish),
on both the Linux/macOS and Windows command blocks -- it likely went
unnoticed on Linux specifically in this session because earlier rounds'
Linux verification never re-ran step 4 from a truly fresh clone/build
directory after `BUILDING.md` was written; whatever `N64Recomp` binary was
used for those checks was almost certainly built earlier, before this
target-naming detail mattered, by whatever ad hoc command produced it at
the time. Fixed both command blocks in `BUILDING.md` to
`--target N64RecompCLI`, with a note explaining the executable's output
filename is still `N64Recomp.exe`/`N64Recomp` so the later "run it" step
doesn't need to change.

Not yet confirmed against an actual Windows build -- this fix should let
step 4 finally produce a real `N64Recomp.exe`, regenerate `RecompiledFuncs/`
for real, and get the final link past the `recomp_entrypoint` symbol. Next
real signal is whether `BattleTanxGARecompiled.exe` links successfully with
the real recompiled code in it.

## 2026-09-28, round 31: found it -- the dev shell itself was initialized for x86, not x64

Asked the user to check `$env:LIB` and confirm the base MSVC v143 build
tools component was installed (it was). The `LIB` answer was the whole
story:

```
...\VC\Tools\MSVC\14.44.35207\ATLMFC\lib\x86;...\VC\Tools\MSVC\14.44.35207\lib\x86;
...\Windows Kits\10\lib\10.0.26100.0\ucrt\x86;...\Windows Kits\10\lib\10.0.26100.0\um\x86
```

Every single entry ends in `\x86`, not `\x64`. The shell this whole session
had been troubleshooting in was never actually an x64 dev environment,
regardless of which shortcut or prompt name the user believed they'd
opened. That single fact explains the `mainCRTStartup` failure completely
and rules out every theory from rounds 27-30: `clang-cl` correctly resolved
to the x64-hosted binary (round 28's fix), correctly compiled and asked
`lld-link` for a `/machine:x64` link (visible in every failing log), and
`-MDd` correctly requested the debug CRT -- but `LIB` only listed the
**x86** copies of `msvcrtd.lib`/`vcruntimed.lib`/etc, so lld-link's
`/DEFAULTLIB:`-driven search for the x64 CRT import libraries found
nothing byte-compatible with a `/machine:x64` object and silently
contributed nothing, rather than erroring with an explicit architecture
mismatch. Every prior fix in this saga (rounds 25-29) was real and correct
for the bug it targeted, but none of them could have fixed this, because
none of them touched which dev-environment script had run.

No repo change for this one -- it's purely about which Start Menu shortcut
gets launched. Added a `BUILDING.md` sanity-check step (verify `$env:LIB`/
`%LIB%` contains `\x64` segments, not `\x86`, before doing anything else)
so a future reader hits this fast instead of chasing it through five
misleading compiler/linker errors the way this session did. If the user's
`build\` directory picks up a working x64 dev shell from here, the next
real signal is whether `BattleTanxGARecompiled` actually finishes linking.

## 2026-09-28, round 30: round 29's revert changed nothing -- this isn't a repo bug, it's the user's local toolchain/environment

Pulled round 29's revert, reconfigured. Identical failure, and this time
the compile command shows `--target=` is genuinely gone
(`clang-cl.exe  /nologo   /DWIN32 /D_WINDOWS  /Zi /Ob0 /Od /RTC1 -MDd ...`,
no target triple at all) -- yet `lld-link: error: <root>: undefined symbol:
mainCRTStartup` reproduces byte-for-byte identically. That rules out every
`CMakeLists.txt` change made in rounds 27-29: none of them were ever the
actual cause. This failure is happening entirely inside CMake's own
minimal one-.c-file "Check for working C compiler" self-test, which uses
none of this repository's own compile flags, include paths, or link
settings -- it's generated fresh by CMake itself every time, using only
`/DWIN32 /D_WINDOWS /Zi /Ob0 /Od /RTC1 -MDd` (CMake's fixed default ABI-
check flags) against a trivial `int main()`. There is nothing left in this
repo's build configuration that could be causing this.

Working theory, not yet confirmed: this is a local Visual Studio
installation/environment problem, not a code or CMakeLists.txt problem.
Two candidates flagged for the user to check directly (this session has no
Windows machine to check them on):
1. Whether `LIB` is actually populated in that shell (`$env:LIB` in
   PowerShell / `%LIB%` in cmd) -- if it's empty or missing the VC Tools
   MSVC lib directory specifically, the CRT import libraries that supply
   `mainCRTStartup` (`msvcrtd.lib`, `vcruntimed.lib`, etc.) wouldn't
   resolve even though they're normally pulled in automatically via a
   `/DEFAULTLIB:` directive clang-cl embeds for `-MDd`, rather than being
   named explicitly on the link line (the actually-named libs in the
   failing command -- kernel32.lib, user32.lib, etc. -- come from the
   Windows SDK, a separate component, and those aren't failing).
2. Whether the base "MSVC v143 - VS 2022 C++ x64/x86 build tools"
   component (not just "C++ Clang Compiler for Windows") is actually
   installed -- clang-cl doesn't ship its own copies of the CRT import
   libraries; it relies on the co-installed MSVC toolset's
   `VC\Tools\MSVC\<version>\lib\x64\` for those. If that base component
   didn't get installed alongside the Clang one, the referenced default
   libs may not exist on disk anywhere, causing exactly this failure
   pattern with no "cannot open file" diagnostic (since the reference
   itself may not even be getting embedded/considered, vs. embedded-but-
   unresolvable -- both would look similar from the outside without
   further isolation, e.g. a bare clang-cl+lld-link repro outside CMake).

## 2026-09-28, round 29: round 27's --target forcing was itself the bug -- reverted now that round 28's exact-path pin is the real fix

The user pulled round 28's fix (explicit full path to the x64-hosted
`clang-cl.exe`) and reconfigured. CMake's "Check for working C compiler"
step now correctly resolved and invoked
`.../VC/Tools/Llvm/x64/bin/clang-cl.exe` (confirmed in the log) -- and
still hit the *exact same* failure as round 28:

```
lld-link: error: <root>: undefined symbol: mainCRTStartup
```

This is the tell: round 27's `CMAKE_C_COMPILER_TARGET`/
`CMAKE_CXX_COMPILER_TARGET` forcing (`x86_64-pc-windows-msvc`) was never
actually necessary, and is the thing causing this failure. Before round 27
existed, this exact CMake self-test (and everything after it) passed
without any explicit `--target=` flag -- rounds 25/26's real failures were
never about this trivial test-compile step at all, only about which
physical clang-cl got invoked for the *project's own* source files later
in the build. Once round 28 pinned the exact x64-hosted binary by full
path, that binary's own natural default target is already
`x86_64-pc-windows-msvc` -- forcing the same value explicitly, redundantly,
via `CMAKE_C_COMPILER_TARGET` apparently changes clang-cl's internal
toolchain-selection path enough to break its implicit embedding of the CRT
default-library directive (the `/DEFAULTLIB:` COFF directive derived from
`-MD`/`-MDd`/etc that normally tells the linker which import library
supplies `mainCRTStartup`) -- reproduced identically on CMake's own
minimal one-file test program, with zero project-specific code involved,
so this isn't specific to anything in this repo's own sources.

Reverted round 27's `CMakeLists.txt` change entirely. The real, sufficient
fix is round 28's: pin `CMAKE_C_COMPILER`/`CMAKE_CXX_COMPILER` to the exact
`Tools\Llvm\x64\bin\clang-cl.exe` path (already in `BUILDING.md`). No
`--target=` forcing needed once the right binary is the one actually being
invoked -- it already knows its own architecture.

Not yet confirmed against an actual Windows build -- same standing caveat
as rounds 25-28. If `mainCRTStartup` still comes up undefined on the next
attempt even without the reverted flag, the next thing to check is whether
`LIB` (the environment variable naming where the CRT/Windows SDK import
libraries live, normally set by the VS dev shell launcher itself) is
actually populated in that shell -- `echo $env:LIB` in PowerShell or
`echo %LIB%` in cmd should show several semicolon-separated paths; if it's
empty, the dev environment wasn't actually initialized for that window
despite its name/shortcut.

## 2026-09-28, round 28: round 27's --target fix wasn't enough on its own -- the wrong clang-cl binary needs to be avoided, not compensated for

After deleting `build/` and reconfiguring fresh (picking up round 27's
`CMAKE_C_COMPILER_TARGET`/`CMAKE_CXX_COMPILER_TARGET` forcing), CMake's own
"Check for working C compiler" step got further -- the test object file
compiled fine this time with `--target=x86_64-pc-windows-msvc` visibly in
the command line -- but then failed at **link**:

```
lld-link: error: <root>: undefined symbol: mainCRTStartup
```

The compiler CMake resolved for bare `-DCMAKE_C_COMPILER=clang-cl` was, once
again, `VC\Tools\Llvm\bin\clang-cl.exe` (the 32-bit-hosted copy), not
`VC\Tools\Llvm\x64\bin\clang-cl.exe`. Forcing the target triple (round 27)
was necessary but not sufficient: it fixed the actual code generation
(hence the successful compile), but apparently that 32-bit-hosted binary's
default-CRT-library selection (the `/DEFAULTLIB:` directive normally
embedded into the object file based on the `/MDd`/`/MD` flag, which is what
tells the linker which CRT startup object provides `mainCRTStartup`) either
isn't emitted correctly, or isn't the x64 variant, when that particular
binary is forced to cross-target x64 via `--target=`. Whatever the exact
mechanism, compensating for the wrong binary via flags is fragile; the real
fix is to not invoke that binary at all.

Changed course: instead of relying on PATH to resolve bare `clang-cl` (which
has now picked the wrong one on this exact machine at least twice, in two
different shell sessions, despite both allegedly being launched from an
"x64 Native Tools Command Prompt for VS 2022"), `BUILDING.md`'s Windows
section now has the user set `CMAKE_C_COMPILER`/`CMAKE_CXX_COMPILER` to the
literal full path of `VC\Tools\Llvm\x64\bin\clang-cl.exe`, removing the
ambiguity entirely rather than trying to out-flag it. Left round 27's
`CMAKE_C_COMPILER_TARGET`/`CMAKE_CXX_COMPILER_TARGET` forcing in
`CMakeLists.txt` in place too, as a harmless (no-op when the right binary is
already used) second line of defense.

Not yet confirmed against an actual Windows build -- same standing caveat
as rounds 25-27. If explicitly pointing at the x64-hosted binary doesn't
clear this on the next attempt, the next thing to check is whether `LIB`
(the environment variable that tells `link.exe`/`lld-link.exe` where the
CRT/Windows SDK import libraries live) is actually set in that shell --
`vcvarsall.bat`/the Native Tools shortcut should set it, but if the user's
shortcut or script is stale or was edited, it might not be.

## 2026-09-28, round 27: round 26's fix worked too -- next failure was a silent 32-bit build, not a code bug

The user's next attempt got past `RecompiledFuncs` and reached `librecomp`
(`config_option.cpp`, `eep.cpp`, `config.cpp`), failing with:

```
recomp.h(62): error: use of undeclared identifier '_mul128'
recomp.h(66): error: use of undeclared identifier '_umul128'
mods.hpp(54): error: static assertion failed due to requirement 'sizeof(unsigned int) == 8'
    static_assert(sizeof(std::size_t) == 8);
```

Both are symptoms of one root cause, not two separate bugs: the build was
compiling for **32-bit x86, not 64-bit x64**. `_mul128`/`_umul128` are
128-bit-multiply intrinsics that only exist for x64 targets -- on x86 they
are genuinely undeclared, by design, not a missing include. `size_t` being
4 bytes only happens on a 32-bit target. Corroborating evidence: the
compiler path in this failing log was
`...\VC\Tools\Llvm\bin\clang-cl.exe` (no `\x64\`), whereas round 25/26's
working steps used `...\VC\Tools\Llvm\x64\bin\clang-cl.exe`. Visual Studio
ships both a 32-bit-hosted and a 64-bit-hosted clang-cl.exe under
`VC\Tools\Llvm\`; which one wins on PATH -- and what target architecture it
defaults to without an explicit `--target=`/`-m64` -- isn't fully pinned
down by running in an "x64 Native Tools Command Prompt" alone, at least not
reliably enough to trust across a whole multi-hundred-target build.

Fixed at the CMake level rather than by telling the user to pass yet more
manual flags: `CMakeLists.txt` now sets `CMAKE_C_COMPILER_TARGET` /
`CMAKE_CXX_COMPILER_TARGET` to `x86_64-pc-windows-msvc` on `WIN32`, **before**
the `project()` call. This has to be before `project()` -- that's where
CMake runs its own compiler ABI detection (`CMAKE_SIZEOF_VOID_P`), and this
repo's own `CMakeLists.txt` already branches on
`CMAKE_SIZEOF_VOID_P EQUAL 8` in a couple of places (the `-march=nehalem
-fms-extensions` block, and the Linux/Vulkan compile-definitions block) --
setting the target only via `CMAKE_CXX_FLAGS` after `project()` would have
fixed the actual compiled output's architecture while leaving CMake's own
internal ABI bookkeeping (and anything gated on it) still thinking it's a
32-bit build. Explicitly forcing the target this way is a no-op when the
correct x64 clang-cl was already being used, so it's safe either way.

This is a CMake **cache** issue too, not just a source fix: the user's
existing `build/` directory has stale (wrong-architecture) ABI detection
results baked into its `CMakeCache.txt`, generated before this fix existed.
Told the user to delete `build/` entirely and reconfigure from scratch
rather than relying on ninja's automatic incremental reconfigure, since
that wouldn't redo compiler ABI detection on its own.

Not yet confirmed against an actual Windows build -- same standing caveat
as rounds 25-26.

## 2026-09-28, round 26: round 25's fix worked -- and surfaced the same clang-cl `-include` bug a second time, on `RecompiledFuncs`

After round 25's `/FI cstdint` fix, the user's next Windows build attempt got
past `rmlui_core`'s PCH entirely (confirming that fix) and reached a new,
different failure at `RecompiledFuncs`'s own placeholder source:

```
clang-cl: warning: unknown argument ignored in clang-cl: '-include'
clang-cl: error: cannot specify '/Fo...' when compiling multiple source files
```

Same root cause as round 25, different symptom. `CMakeLists.txt`'s
`target_compile_options(RecompiledFuncs ...)` force-includes
`include/btga_recomp_hooks.h` (declarations for `[[patches.hook]]` entries)
via bare GNU-style `-include <path>` passed as two separate command-line
tokens. clang-cl doesn't recognize that two-token form at all -- it emits a
non-fatal "unknown argument ignored" warning for the bare `-include` token,
then treats the now-orphaned path token (`.../btga_recomp_hooks.h`) as a
second **input source file** rather than part of an include flag, which
makes it a genuine second source file on the command line alongside
`recompiled_funcs_placeholder.c` -- and clang-cl refuses to combine an
explicit `/Fo<output>` with multiple inputs. Round 25's case looked
different (a missing-file error, not a multiple-inputs error) only because
that flag was a single SHELL-quoted token (`-include cstdint`) rather than
two separate tokens; the underlying incompatibility (clang-cl not
understanding GNU `-include` at all) is the same.

Fixed the same way as round 25: `/FI<path>` (single token, no space needed
since a full path has no spaces to worry about here) when `MSVC` is set,
keeping `-include <path>` on GCC/Clang. Also proactively applied the same
fix to the other, currently-dormant `-include` usage in `CMakeLists.txt`
(the `rsp_stock_compat.hpp` force-include on `rsp/battletanx_audio.cpp` and
`rsp/f3dex.cpp` -- guarded by `if(EXISTS .../rsp/battletanx_audio.cpp)`,
which doesn't exist yet per PROGRESS.md item 6, so it wasn't hit in this
build, but it's the identical pattern and would have hit the identical bug
the moment RSP microcode work starts).

Not yet confirmed against an actual Windows build -- same caveat as round
25, this session has no Windows machine, so this is reasoned from the exact
same evidence pattern (a working `/FI` flag for the PCH header sitting right
next to a broken `-include` flag in round 25's failing command) rather than
verified directly. Next Windows build attempt is the real test.

## 2026-09-28, round 25: first real Windows build attempt -- found and fixed a clang-cl/PCH bug in our own `-include cstdint` workaround

The user attempted the actual Windows build for the first time (this project
had only ever been built on Linux before this). Two Windows-specific bugs
found earlier by code review alone (missing `SDL_SysWMinfo`-based HWND path
in `src/main/main.cpp`, unconditional reference to the nonexistent
`icons/app.rc`) did NOT surface as build errors, i.e. those fixes held.

A new, real error did surface, at the very first C++ file to build:
`rmlui_core`'s CMake-generated `cmake_pch.cxx`, with clang-cl reporting
`error: no such file or directory: 'cstdint'`. Traced to our own
`CMakeLists.txt` fix (added earlier this project, for a *different*,
Linux-side problem: upstream RmlUi 6.0 uses `uint32_t`/`uint8_t` etc.
without including `<cstdint>`, which a current libstdc++ rejects under
Clang) -- `target_compile_options(... "-include cstdint")` on
`rmlui_core`/`rmlui_debugger`/`recompui`.

That GNU-style `-include <bare-name>` flag apparently doesn't reliably
resolve a standard-library header by name under clang-cl specifically while
it's *also* generating a precompiled header (`/Yc`) in the same invocation --
even though the same command's `/FI` flag (MSVC-native forced-include,
already used by CMake's own PCH machinery to force-include `cmake_pch.hxx`
in that exact command) presumably works fine, and even though plain
`#include <...>` resolution elsewhere in the same build (e.g. `lunasvg`'s
`svgelement.cpp`, which uses `std::unique_ptr`) was never a problem. The two
other `-include` usages in this repo's own `CMakeLists.txt` (the
`btga_recomp_hooks.h` force-include on `RecompiledFuncs`, and the
`rsp_stock_compat.hpp` force-include for stock RSP microcode source files)
were not touched -- both pass a full absolute path rather than a bare
standard-library header name, so they don't route through the same
name-lookup path and aren't expected to hit this.

Fix: made the force-include compiler-aware. When `MSVC` is true (CMake sets
this for clang-cl too, via its MSVC-compatible frontend variant, not just
real `cl.exe`), use `/FI cstdint` instead of `-include cstdint`; keep the
GNU spelling for GCC/Clang on Linux, where it was already working.

This was found and fixed from the user's pasted build log alone -- no
Windows machine available in this session either, so the fix is reasoned
from the evidence (the failing flag, and the working `/FI` flag right next
to it in the same failing command) rather than confirmed by a green
Windows build yet. If the next attempt gets further, that's the confirmation;
if `/FI cstdint` itself turns out not to work the same way, the fallback is
to drop precompiled headers for these three targets on Windows entirely
(`set(RMLUI_PRECOMPILED_HEADERS OFF)` before `add_subdirectory(RecompFrontend)`)
rather than fighting the force-include mechanism further.

## 2026-09-28, round 24: wrote the 12 stock-runtime compat shims -- BattleTanxGARecompiled links, launches, and fails exactly where this sandbox's missing GPU says it should

Wrote `src/game/stock_runtime_compat.cpp` (COP0 status read, the 4 thread-
scheduler internals, SI access-queue creation, timer/VI internals) and
`src/game/controller_pak.cpp` (the 7 Controller Pak filesystem internals),
filling every symbol round 23 found missing. These exact paths were
already anticipated in `CMakeLists.txt`'s `BTGA_FORKED_RUNTIME` check.

None of this could be derived from public documentation alone with
confidence, so each function's real argument registers were checked
directly against how *this ROM's own code* actually calls it (found via the
same rabbitizer-based disassembly used throughout rounds 21-22):

- `__osGetSR_recomp`: returns 0, matching the established pattern for every
  other COP0 access in this ROM (already nopped via instruction patches) --
  nothing anywhere emulates real COP0 state.
- `__osEnqueueThread`/`__osDequeueThread` confirmed to take `(queue, thread)`
  in `$a0`/`$a1` at their real call sites (e.g. `jal __osEnqueueThread` at
  `0x80110614` with `$a0 = lw 0x8($t6)`, `$a1 = move $a1, $t6`) --
  implemented as thin wrappers around `ultramodern::thread_queue_insert`/
  `_remove`/`_pop`, which already do the same guest-memory OSThread-queue
  manipulation for the exported `osStartThread`/etc. `__osDispatchThread`
  maps to `ultramodern::run_next_thread_and_wait` (real hardware does this
  with a raw register/COP0 context switch; ultramodern does it with host
  threads + semaphores instead, so this is a translation of intent, not a
  literal port).
- `__osSiCreateAccessQueue`: real behavior read directly from this ROM's
  own bytes at its address (never recompiled since N64Recomp ignores it,
  but the raw bytes are still sitting right there in the ROM to
  disassemble) -- it's textbook libultra: `osCreateMesgQueue(&0x803B04F8,
  &0x803B04F0, 1)` then `osSendMesg(&0x803B04F8, NULL, 0)`, both already-
  real (not stubbed) exported functions in this ROM's own trusted symbol
  table. Replicated verbatim against the same two addresses so anything
  that later blocks on that queue doesn't deadlock waiting for a message
  that would otherwise never be posted.
- `__osTimerInterrupt`/`__osViSwapContext`: both called with zero arguments
  from this ROM's VI manager thread, matching their real void-void
  prototypes -- made no-ops, since ultramodern already manages both VI
  swaps and timer expiry through its own separate mechanism and duplicating
  that bookkeeping risked the two fighting each other. Flagged as the least
  certain of the six stock_runtime_compat.cpp shims -- revisit first if VI
  timing or timer-driven gameplay ever misbehaves once this is testable.
- The 7 Controller Pak functions: `src/main/main.cpp` already reports no
  pak connected on any port, so none of these need real protocol/storage
  behavior -- they return a consistent non-zero failure (`__osContAddressCrc`
  aside, which is pure arithmetic with no I/O and gets a real implementation
  from general familiarity with the public N64 pak-addressing CRC, flagged
  as not independently checked against a primary source). Revisit if real
  Controller Pak support (rumble or pak saves) is ever wanted.

**Result**: `BattleTanxGARecompiled` links (18.8MB, up from round 22's 15.8KB
placeholder -- confirms all 1300 recompiled functions are now actually
referenced and included) and, when run in this sandbox, correctly falls back
to "no audio device" (no ALSA card here) and then exits cleanly with
`Failed to create window: Vulkan support is either not configured in SDL or
not available` -- exactly the right failure, in exactly the right place,
for a container with no GPU/display. This confirms the boot path (SDL init
-> audio fallback -> window/renderer creation -> `recomp::start`) all runs
correctly up to the point real graphics hardware is required. Testing
further (does the launcher menu appear, does `recomp_entrypoint` run, does
the game boot) needs a machine with a real display and the actual ROM,
which this cloud sandbox is not.

## 2026-09-28, round 23: wrote the real entry point -- and hit exactly the wall PROGRESS.md item 7 predicted

Wrote `src/main/main.cpp`, the piece round 22 flagged as missing (nothing
called `recomp_entrypoint`, so the linker dropped all the recompiled game
code as unreferenced). It is the generic ultramodern/librecomp/recompui
plumbing every project on this runtime needs, with no audio resampling
bridge or launcher theming yet:

- Registers one `recomp::GameEntry` for this ROM: real entry point
  (`0x80071000`), and a real `rom_hash` -- **not** the N64 header CRC1/CRC2,
  but `XXH3_64` of the whole normalized big-endian `.z64` (computed directly
  against the ROM this project has been developed against:
  `0x9c7467e763553529`, `pip install xxhash`), since that's what
  `librecomp/src/recomp.cpp`'s `check_hash` actually compares against.
- `save_type` is `SaveType::AllowAll` -- this ROM's real save type
  (EEPROM/SRAM/FlashRAM) has never been determined; that's real
  undone work, not a considered choice.
- `get_rsp_microcode` returns `nullptr` unconditionally. RT64 ships its own
  generic F3DEX-family GBI interpreters (`lib/rt64/src/gbi/*.cpp` -- F3D,
  F3DEX, F3DEX2, F3DGolden, F3DPD, F3DWave, F3DZEX2, L3DEX2, S2DEX, S2DEX2,
  Extended -- all already built successfully as part of round 22's RT64
  build) that handle GFX tasks via HLE without needing this game's own
  recompiled microcode, so graphics may work without any RSP work at all.
  Audio tasks have no such fallback -- the game will hit
  `quick_exit` printing the unhandled task type the first time it submits
  an `M_AUDTASK`, which is expected until PROGRESS.md item 6 happens.
- No font is registered (`register_primary_font` call is commented out) --
  there's no font file under `assets/` yet, so RmlUi has nothing to render
  UI text with. The launcher menu will likely be visually broken (invisible
  or fallback-glyph text) until one is added.
- Audio playback is a plain `SDL_QueueAudio` push with no resampling --
  functional enough to tell whether audio comes out at all, not tuned to
  sound clean.
- Discovered by trying to actually link it: `recompui`'s own code declares
  `extern SDL_Window* window;` (`ui_state.cpp`) and `default_launcher_init_
  callback` (`ui_launcher.cpp`) reads a global `std::vector<recomp::
  GameEntry> supported_games` **by that exact name** -- these aren't
  optional customization points, they're required extern symbols any game
  project using this frontend must define. Neither is documented anywhere
  outside the source itself; found both only from the linker's undefined-
  reference output naming them.
- Fixed a real `CMakeLists.txt` bug this surfaced: `recompui` and
  `recompinput` (and, separately, `RecompiledFuncs` and `librecomp`/
  `ultramodern`) reference each other's/each layer's symbols without CMake
  knowing about the cross-target cycle, so a single left-to-right static-
  archive scan left resolvable symbols (`recompui::controls_page`) undefined
  depending on which object a given `.a` happened to pull in first on its
  one pass. Wrapped the whole `target_link_libraries(BattleTanxGARecompiled
  ...)` list in `-Wl,--start-group`/`--end-group`. Learned the hard way that
  this has to be literal arguments *inside* the same `target_link_libraries`
  call -- two separate `target_link_options` calls (one for
  `--start-group`, one for `--end-group`) do NOT interleave with the
  library list in call order; CMake collects link options and link
  libraries into separate property lists and concatenates them at fixed
  positions in the final command regardless of when each was called, so
  both flags landed adjacent to each other before the library list instead
  of wrapping it.
- Corrected `patches/recompui_event_structs.h` (added in round 22) to
  exactly match `lib/RecompFrontend/recompui/include/recompui/
  event_structs.h` -- an actual reference copy sitting in that include
  directory for exactly this purpose that a plain grep for the filename
  `ui_types.h`'s own comment names ("must be kept in sync with
  patches/recompui_event_structs.h") had missed on the first pass. My
  hand-derived version used different enum names/types (`int32_t` instead
  of `bool`, `RECOMPUI_EVENT_TEXT` instead of `UI_EVENT_RESERVED1`, etc.) --
  functionally equivalent, but there was no reason to diverge from the
  library's own canonical copy once it was found.

**Where it stands now**: the link fails on exactly 12 undefined
`*_recomp` symbols, all C functions our recompiled code calls that N64Recomp's
built-in `reimplemented_funcs` list expects some runtime to provide, and
neither `librecomp` nor `ultramodern` do (confirmed by grepping their
entire source for each name -- zero matches, not a link-order problem this
time). This is precisely PROGRESS.md item 7,
"stock-runtime compatibility shims" -- it's now confirmed (not just
suspected) that Global Assault needs hand-written implementations of
these. The 12 symbols split into four real
subsystems, none implemented yet:
  - `__osGetSR_recomp` -- COP0 Status register read.
  - `__osDequeueThread_recomp`, `__osDispatchThread_recomp`,
    `__osPopThread_recomp`, `__osEnqueueThread_recomp` -- libultra thread
    scheduler internals (called from this ROM's own `osDestroyThread`/
    interrupt-handler code, not just from the exception-vector dead code
    already stubbed in `battletanxga.us.rev0.toml`).
  - `__osContAddressCrc_recomp`, `__osPfsSelectBank_recomp`,
    `__osContRamWrite_recomp`, `__osContRamRead_recomp`,
    `__osCheckPackId_recomp`, `__osPfsRWInode_recomp`,
    `__osRepairPackId_recomp` -- Controller Pak (memory card) filesystem
    internals, exactly the `controller_pak.cpp`-shaped gap the CMakeLists.txt
    comment already flagged as unknown.
  - `__osSiCreateAccessQueue_recomp` -- SI (controller port) access queue
    setup.
  - `__osTimerInterrupt_recomp`, `__osViSwapContext_recomp` -- timer
    interrupt and VI (video interface) context-swap internals.

Next step: write real implementations for these 12 functions (a genuine
new round of work, not a quick patch -- four distinct subsystems, most
needing to be understood from libultra's real behavior rather than this
ROM's own disassembly, since these are OS-layer internals the game calls
into rather than game logic).

## 2026-09-27, round 22: first full build -- `BattleTanxGARecompiled` links and runs

Checked out the submodules `.gitmodules` had listed but that had never
actually been added (`git submodule add` for N64ModernRuntime,
RecompFrontend, rt64, plus all of rt64's own ~16 nested submodules and
N64ModernRuntime's/RecompFrontend's own few), installed the missing system
deps (`libvulkan-dev`, `libsdl2-dev`, `libgtk-3-dev`), and iterated the full
CMake + ninja build against round 21's clean N64Recomp output until it
linked. `./build/BattleTanxGARecompiled` now exists and runs (exit 0 --
it's still the placeholder `main()`, see below for what that means).

Two kinds of work this round:

**More symbol-table bugs, found because N64Recomp not erroring during its
own analysis pass doesn't mean the C it generates actually compiles.**
Round 21 declared victory at `N64Recomp`'s exit code 0; round 22 found 9
more function-boundary problems that only surfaced once `gcc` tried to
compile `RecompiledFuncs/*.c`:
- A branch/jump leaving its function is only turned into a proper tail
  call when the target is the exact START of some known function
  (`recompilation.cpp`'s `functions_by_vram.find`); otherwise N64Recomp
  emits `goto L_<addr>` to a label that's never defined, and `gcc` fails
  with "label ... used but not defined". Found and fixed 9 of these by
  splitting the target function at that exact address, including one
  chain reaction (splitting `func_800DB1B0` revealed a *second* branch
  into what became the new `func_800DB258`, needing a further split) --
  wrote a small script that repeats the branch-target scan and
  auto-splits until none remain, rather than fixing them one rebuild at a
  time.
- A write to `$zero` (other than the literal canonical nop encoding)
  compiles to invalid C (`0 = ...;`), since N64Recomp's codegen doesn't
  special-case it. `rabbitizer`'s `outputsToGprZero()`/`isNop()` catch
  this class directly -- found `and $zero,$zero,$zero`, `mfhi $zero`,
  `sllv/srlv $zero,...` and more, all the same trailing-garbage-word
  pattern as round 21's fixes, plus five more fully-fake ~0x10-0x20-byte
  entries in the same persistently bad 0x8011axxx neighborhood.
- The hardest class: a garbage word that decodes as a **fully plausible,
  syntactically valid instruction with real-looking operands** --
  `beql $s2, $s5, ...`/`bne $t3, $t6, ...` built from what's actually
  mid-string ASCII bytes. Nothing in a static per-instruction check flags
  these; the only tell is where their *computed branch target* lands.
  Found 3 this way (`func_800E5BB8`, `func_800F7EC0`, and
  `func_800F8660` -- the last one had actually been logging as an
  "Indirect tail call" during N64Recomp's own analysis with no warning at
  all, then still broke the C compile; **N64Recomp's own log output not
  complaining about a function is not proof it will compile**). Also
  found two ENTIRE functions this way that round 21 had wrongly kept as
  real code (`func_8014749C`, `func_80147740` -- every single instruction
  in both was this same repeating-word garbage, `0x52945294`, matching
  round 16's already-known texture/palette data pattern; deleted both).
- Wrote a proactive full-corpus sweep for "a branch/jump target that is
  neither inside its own function nor the start of any known function" to
  catch the rest of this category in one pass instead of one rebuild
  error at a time -- converged to 0 remaining after applying its findings
  (except the one deliberately-left-alone jump-table case in
  `func_800F8660`, later fixed for real once the C compiler caught it too).
- `n_alEnvmixerPull`'s own stub (round 21) needed to extend to a second
  function, `func_801000B0`, split out of it by the branch-target sweep --
  it contains the same unanalyzable jump table, so it's stubbed for the
  same reason.

**Missing pieces in the actual CMake/build wiring**, none of which had
ever been exercised against a real build before:
- `include/btga_recomp_hooks.h` (force-included into every
  `RecompiledFuncs/*.c`, per `CMakeLists.txt`) didn't exist. Everything
  the current hooks need (`ctx`, `S32`/`S64`/`U32`/`U64`) already comes
  from N64Recomp's own generated `recomp.h`, so this is a placeholder for
  now -- add real declarations here as future hooks need them.
- The `patches/*.c` -> `patches.elf` -> `N64RecompCLI patches.toml` ->
  `RecompiledPatches/patches.c` pipeline (`PatchesLib` in
  `CMakeLists.txt`) assumed real patch sources and a `patches.toml` that
  don't exist yet (PROGRESS.md item 8 is explicitly not started).
  Guarded it the same way `RecompiledFuncs`/`BattleTanxGARecompiled`
  already guard their own not-yet-written sources: build `PatchesLib` as
  an empty placeholder until real patches exist, instead of failing
  outright (`ld.lld: error: no input files`).
- `lib/RecompFrontend/recompui/src/api/ui_api_events.cpp` unconditionally
  `#include`s `patches/ui_funcs.h` (marked `// TODO: Forced game
  includes`) for a `RecompuiEventData` struct/enum set that's meant to be
  generated per-game. Wrote `patches/recompui_event_structs.h` by hand
  from the actual field usage in that file plus the enum values in
  `lib/RecompFrontend/recompui/src/elements/ui_types.h` (which even names
  the expected filename in a comment -- "must be kept in sync with
  patches/recompui_event_structs.h"), and had `ui_funcs.h` include it.
  This is real, needed-now content (unlike the hooks placeholder above),
  not a stub -- but still has no actual game callback declarations in it
  yet, since there are no UI-driving patches to declare.

**What "runs" means right now**: `BattleTanxGARecompiled` links
successfully with all 1300 recompiled functions in `RecompiledFuncs`, all
of RT64/N64ModernRuntime/RecompFrontend, and executes -- but `src/main/`
and `rsp/` are still empty (see `CMakeLists.txt`'s own placeholder-`main()`
fallback), so nothing calls `recomp_entrypoint` or drives the
ultramodern runtime loop yet, and the linker drops the unreferenced
`RecompiledFuncs`/`PatchesLib` object code entirely (hence the ~15KB
binary). Writing that entry point (`src/main/*.cpp`) is the next real step toward the game
actually running, ahead of or alongside PROGRESS.md's items 6-8.

## 2026-09-27, round 21: first clean N64Recomp run -- `N64Recomp battletanxga.us.rev0.toml` exits 0

The big one. Round 20 produced a well-formed config; this round is the
whole debugging loop of actually running it against real `N64Recomp` until
it stopped erroring, function by function. Ends with exit code 0, 1288
functions, 27 output `.c`/`.h` files in `RecompiledFuncs/` (gitignored, not
committed -- regenerate with `N64Recomp battletanxga.us.rev0.toml` from the
repo root once the ROM is in place). Every fix below is applied to
`battletanxga.us.rev0.toml`, `BattleTanxGASyms/battletanxga.us.rev0.syms.toml`,
and the two source `BattleTanxGASyms/*.toml` pieces it's assembled from.

Fixed, roughly in the order N64Recomp's own errors surfaced them:

1. **The whole `[patches] ignored`/`renamed` list from round 19 was
   redundant and actively broke the build.** N64Recomp has its own
   built-in `reimplemented_funcs`/`ignored_funcs`/`renamed_funcs` lists
   (`src/symbol_lists.cpp`, ~440 names) that it applies to matching
   functions *before* it even reads the config's own ignored/renamed
   lists, renaming them to `name_recomp`. Listing a name in both places
   caused "Function X is set as ignored in the config file but does not
   exist!" (it had already been renamed by the time the config-driven
   pass ran). Diffed our 71 names against N64Recomp's built-in set: all
   71 overlap, 0 remaining that need declaring ourselves. Deleted that
   whole section. Any instruction patch or hook targeting one of those 71
   names needed its `func` updated to `name_recomp` to match.
2. **`__libm_qnan_f`** (in the trusted function list from n64sym) turned
   out to be a libm quiet-NaN float *data* constant, not a function ("Unhandled
   instruction: INVALID" trying to disassemble it as MIPS). Removed.
3. **`sync` and `cache`**: N64Recomp's recompiler doesn't implement either
   instruction at all. Nopped every real occurrence (`sync`: 4 icache/
   dcache-init loops; `cache`: 2 more of the same -- the other `cache`
   users, `osInvalDCache`/`osInvalICache`/`osWritebackDCache*`, are in
   N64Recomp's built-in `reimplemented_funcs`, so their bodies are never
   recompiled at all and don't need patches). Finding the real `sync`
   instructions needed a slightly non-obvious scan: its encoding allows a
   nonzero "stype" hint in bits that a naive all-zero-word search would
   miss (confirmed against capstone's decode of the real bytes).
4. **`mfc0`/`mtc0` for anything but cop0 register 12 (Status)**: N64Recomp
   only implements register 12. Everything else ("Unhandled cop0 register
   in mfc0/mtc0: N") is exception-vector dead code under a recompiled
   runtime (EPC/Cause/ErrorEPC reads and writes, and one function that
   dumps every single cop0 register as part of an exception-context save)
   -- nopped 27 mtc0 + 3 eret (round 18) + 41 more mfc0 (this round). Two
   whole functions (`func_8007919C`, `func_80079260`) and a second
   exception-dispatcher copy (`__osException_80104FB0`) had unconditional
   jumps INTO other functions' interiors that no per-function static
   recompiler can handle ("Unhandled branch ... to <mid-function
   address>") -- stubbed all three outright (`[patches] stubs`) rather
   than patching every individual instruction, since none of it can ever
   run under the recompiled runtime anyway.
5. **`movz`/`movn`, trap instructions (`tltu`/`tgeu`), `dmtc0`, `jalr`
   with a non-`$ra` link register**: none of these are implemented by
   N64Recomp's recompiler. `tltu`/`tgeu` were two genuine compiler-inserted
   assertion checks (nopped, safe -- they only ever fire on a bug). Every
   `movz`/`movn`/`dmtc0`/degenerate-`jalr` occurrence turned out to be a
   **data misdecode**, not real code (see next point).
6. **The recurring pattern, by far the most work this round: gap-guessed
   function sizes swallowing whatever came after the real code.** Round
   14's splat-based sizing used "distance to the next known symbol" as a
   function's size, which is only right when nothing sits between two
   real functions. In practice there's often a short string constant, a
   float/jump-table literal pool, or (worse) a completely separate second
   function packed into that same gap. N64Recomp's recompiler disassembles
   a function's *entire* declared byte range, so any of that trailing
   junk being mistaken for code is fatal the moment it decodes into
   something N64Recomp can't handle (or, worse, into something that
   parses as a *plausible-looking but nonsensical* instruction --
   `movn $zero, $zero, ...`, `jalr $zero, $zero`, `j 0x8C000000`, a branch
   whose computed target lands outside this ROM's entire loaded segment --
   which a simple "is this a valid MIPS word" check doesn't catch).
   Resolved ~30 functions this way, in three shapes:
     - **Pure trailing junk, no real second function**: truncate the
       function's size to end right after its own last real `jr $ra`
       return (confirmed by direct disassembly with `rabbitizer`, the
       same MIPS decoder N64Recomp itself uses -- `pip install
       rabbitizer`). ~20 functions (`func_80089E84`, `func_8008A8C4`,
       `func_800A9B64`, `func_800D84DC`, `func_800EAF6C`, `func_800EFC28`,
       `func_800F28AC`, `func_80113E30`, `func_800EA14C`, `func_800CAE10`
       -- this last one the other direction, undershooting by 0x18 bytes
       and cutting off a shared switch-statement epilogue several branches
       target -- and more).
     - **A real second function hiding in the same declared range**:
       split into two symbols, e.g. `func_800E16D8`/`func_800E1BB0`,
       `func_800F38C0`/`func_800F3B80`, `func_800F1770`/`func_800F17B0`,
       `func_800F6650`/`func_800F6C70`, `func_80099784`/`func_80099830`.
       Any instruction patch or hook whose target address moved into the
       second half needed its `func` reference updated.
     - **A handful of ~2-20 byte entries that were entirely fake** --
       n64sym or the round-11 gap scan produced a "function" at an
       address that's actually a pure ASCII string (`func_8011A3F0`,
       `func_8011A484`, `func_8011A4C0` -- literally in-game UI text like
       "Select one Button..." and "...fire All..."), a plain data
       variable (`osViClock`, `__OSGlobalIntMask`, `__osPiAccessQueueEnabled`
       -- real libultra names, but for globals, not functions), or a
       pointer/dispatch table indistinguishable from the round-15 one at
       0x8011a8 (`func_80119628`, `func_8011A5F0`, both in the same
       0x8011axxx-0x8011bxxx neighborhood). Deleted outright.
7. **Missing functions in gaps our round-11 scan never generated a symbol
   for at all** (not a sizing problem -- no entry existed there). Found
   two ways: (a) reactively, from N64Recomp's own `static_0_<addr>`
   auto-analysis when something's `jal` target had no name
   (`func_8007E118`, `func_800A10E0`, `func_800B95C8`/`func_800B99AC`,
   `func_80114470`); (b) proactively, once the pattern was clear enough to
   be worth automating -- swept every gap between two consecutive known
   functions for a clean, valid instruction run ending in a real `jr $ra`
   before waiting for N64Recomp to trip over it (`func_800BB53C`/
   `func_800BBDC0`, `func_800D0070`, `func_800DEEDC`, `func_800EC778`,
   `func_800F1900`). The proactive sweep needed the branch/jump-target
   plausibility check from point 6 (a `j`/branch to an address outside
   this ROM's own 0x80070000-0x80180000 loaded segment is data, not a
   real control-flow edge) to avoid false negatives.
8. **`n_alEnvmixerPull` stubbed, not fixed**: N64Recomp's static analysis
   couldn't determine the size of a computed jump table this function
   uses ("Failed to determine size of jump table at 0x80077720 for
   instruction at 0x80100120" -- the table isn't in this function's own
   byte range, which the analysis requires). This is CPU-side audio
   envelope-mixing code (the software counterpart to the RSP audio
   microcode's own mixing). Stubbed to unblock the build; unlike
   everything else stubbed this round, this one is **not** known-dead
   code and needs real attention once audio is being worked on (item 6 in
   PROGRESS.md).

Net effect on the symbol table: started this round at 1321 trusted
functions (post round-14), ended at 1288 (many 1:1 replacements from
splits, net loses from the outright-fake deletions, net gains from the
newly-found missing functions -- see `git diff` on
`BattleTanxGASyms/battletanxga.us.rev0.syms.toml` for the exact set).

**Tooling note for next time**: `pip install rabbitizer` gives Python
bindings for the *exact* MIPS decoder N64Recomp itself uses
(`rabbitizer.Instruction(word).isValid()`, `.getOpcodeName()`,
`.disassemble()`) -- far more reliable for this kind of validation than
`capstone`, which is more lenient and both missed real problems (e.g. it
happily decoded a `madd` where rabbitizer correctly said `INVALID`, since
VR4300 doesn't have `madd`) and shares the "syntactically valid but
nonsensical" blind spot for data that happens to decode as some real
instruction. Any future symbol-table cleanup should validate against
rabbitizer specifically, not capstone.

## 2026-09-27, round 20: assembled the real battletanxga.us.rev0.toml -- this project has an actual N64Recomp config file for the first time

Merged rounds 13-19's pieces (the symbol table, the 71-entry ignored/
renamed list, the 30 cop0/eret instruction patches, the 101 division
hooks) into one file, `battletanxga.us.rev0.toml` at the repo root,
in N64Recomp's usual structure (`[input]` / `[patches]` / `[[patches.instruction]]` / `[[patches.hook]]`
in one config). Validated it parses as well-formed TOML and that every
section round-trips to the right counts (Python's `tomllib`: 71 ignored,
71 renamed, 30 instruction patches, 101 hooks).

This is the first time this project has had an actual config file to hand
N64Recomp -- everything before this was symbol-table/patch-list pieces
that hadn't been assembled into the thing the tool actually reads. Still
only covers the first MB's code (see round 17 for why that's believed to
be ~all of it), and still missing any stubs that would have to be found
by inspection (not by name-matching, so not caught by anything done so
far). Running this
config through a real `N64Recomp` build is the natural next checkpoint,
once the toolchain itself is built (`lib/N64ModernRuntime/N64Recomp` per
`BUILDING.md` — not yet done this session, since the submodules aren't
checked out).

## 2026-09-27, round 19: found the real ignored/renamed list -- 71 functions where this ROM's own copy should defer to librecomp

Round 18 deliberately left `stubs`/`ignored`/`renamed` alone rather than
guess at librecomp's API surface. Fixed that properly this round: cloned
`N64Recomp/N64ModernRuntime` and grepped `librecomp/src/*.cpp` for every
function name ending in `_recomp` -- that suffix marks something librecomp
implements natively (139 total, `osInitialize`, `osPiStartDma`,
`__osDisableInt`, the whole `osPfs*`/`osVi*`/`osCont*`/`osFlash*`/
`osEeprom*`/`osVoice*` surface, etc.), not something a recompiled game
should run its own copy of.

Cross-referenced against the trusted symbol table's ~430 n64sym-identified
names: **71 direct matches** -- real functions in this ROM, at real
addresses, that duplicate something librecomp already provides. Generated
`[patches] ignored = [...] renamed = [...]` for all 71
(`BattleTanxGASyms/battletanxga.us.rev0.renamed_ignored.toml`), using the
usual N64Recomp pattern for this (same name in both lists: `ignored` skips recompiling this ROM's own copy, `renamed`
points calls at librecomp's implementation instead).

**Caveat**: this only covers names n64sym already matched by signature.
Configs like this often also stub functions found by inspection rather
than name-matching (e.g. cache-invalidate loops the host doesn't need) --
nothing here does that search yet, so this 71-entry list is a solid start,
not a complete `[patches]` section.

## 2026-09-27, round 18: generated the instruction-level patches N64Recomp's config needs -- cop0/eret nops and guarded div hooks, for real addresses this time

With a trusted, sized symbol table in hand (round 14), did the mechanical
scan an N64Recomp config needs: every `cop0` write and `eret` needs a nop (nothing is emulated),
every `div`/`divu`/`ddiv`/`ddivu` needs a guarded hook instead of running
raw (a real divide-by-zero in the game would otherwise be a host
`SIGFPE`). Decoded these directly from each trusted function's raw
instruction words (same technique as every raw-byte scan this session):

- 27 `mtc0` (cop0 write) instructions, 3 `eret` -- all in places that make
  complete sense (`__osException`, `__osDispatchThread`, `osMapTLBRdb`,
  `__osDisableInt`/`__osRestoreInt`), which is itself a good sign the
  underlying symbol table holds up.
- 101 divisions: 62 `div`, 30 `divu`, 3 `ddiv`, 6 `ddivu`.

Generated real `[[patches.instruction]]` entries for the cop0/eret nops
(`BattleTanxGASyms/battletanxga.us.rev0.instruction_patches.toml`) and
`[[patches.hook]]` entries with the guarded division C for all 101 divides
(`BattleTanxGASyms/battletanxga.us.rev0.div_hooks.toml`), decoding each
instruction's actual `rs`/`rt` operands so the hook text references the
right `ctx->rN` registers rather than being copy-pasted boilerplate.

**Caveat on the div hooks**: the `div`/`divu` (32-bit) hook text follows
the usual N64Recomp pattern. The `ddiv`/`ddivu` (64-bit) hooks are this
project's own extrapolation -- no 64-bit division example was available to
confirm the exact syntax/available macros against. Marked inline in the
file; verify before trusting those 9 specifically.

**Not done yet**: `stubs`/`ignored`/`renamed` (which of the ~430
n64sym-identified functions should defer to librecomp's own
implementations instead of being recompiled from this game's copy) needs
real knowledge of librecomp's exact API surface to get right -- guessing
here risks silently wrong config rather than an honest gap, so left for
when that can be checked properly rather than fabricated. Same for the
main `battletanxga.us.rev0.toml` `[input]`/full config file itself, which
these two files are pieces of but don't yet assemble into.

## 2026-09-27, round 17: tested the "code mostly fits in the first MB" hypothesis directly against the second MB -- confirmed. This changes what "finishing the RE" even means for this project.

Round 16 ended on a hypothesis rather than a fact: no evidence of code
past `0x80171000`, so maybe the game's CPU code footprint just mostly fits
in the first automatically-loaded MB. Tested it directly: ran the same
splat/spimdisasm scan (no symbol seeding, since we have none there) across
the entire second MB (rom `0x101000`-`0x201000`, vram `0x80171000`-
`0x80271000`).

**Result: 12 resync points in the whole MB**, versus 2388 in the first
MB -- roughly a 95x drop in apparent code density. Spot-checked the first
one (`func_8017BA38`): the exact same repeating-nibble texture/asset
pattern (`0x6319`, `0x5AD7`, `0x4A53`, `0x4211`) seen everywhere else
non-code data has turned up in this project. It's a false-positive resync
inside pure data, not a real function, and there's no reason to expect the
other 11 are different.

**This confirms the hypothesis rather than just failing to falsify it**:
this game's actual CPU code is concentrated almost entirely in the first
automatically-loaded MB. The remaining ~7MB is overwhelmingly non-code
asset data -- textures, audio samples, level/model data -- not more
undiscovered game logic. Combined with rounds 14-16 (no overlay system, no
DMA-triggered code loading found, PI DMA usage that does exist is
ordinary), the picture that's emerged is a fairly conventional one for an
N64 game of this era: one resident code segment, everything else is
assets.

**This reframes what's actually left to do on this project.** It was
never "reverse-engineer 8MB of unknown code" -- it's "finish mapping
~1MB of code" (already ~85% function-bounded) plus "build asset-extraction
tooling for the other ~7MB" (textures, audio, levels), which is a
different, generally more mechanical kind of work (known N64 texture/
audio formats, not open-ended disassembly). See `PROGRESS.md` for the
updated roadmap reflecting this.

## 2026-09-27, round 16: closed out the "does code reach outside the first MB" question -- no evidence found, likely because there isn't any (yet)

Checked the rest of round 14's 71 remaining suspects. The large ones
(several 0x2000-0x5000 bytes) turned out to be a third category, not
gap-guessed code: raw bytes at the top few (`func_80164CC4`,
`func_8014CFE4`, `func_80160E58`) are the exact same dense repeating-
nibble pattern (`0x63196319`, `0x5AD75AD7`, ...) round 7 originally
flagged as texture/asset data -- not code, not microcode, just ordinary
non-code asset bytes that happened to fall between two known symbols with
nothing splat or n64sym recognized in between.

Checked the small ones (`<=0x200` bytes, the ones most likely to be real
functions with a real external call) individually. All their out-of-range
`j`/`jal`-shaped targets are either suspiciously round addresses
(`0x88000000`, `0x88080000`, `0x8c000000` -- multiples that don't occur in
real code, a signature of a false opcode match against data/padding) or
single isolated one-off hits with no corroborating pattern. None read as
a real call to real code outside the segment.

**Conclusion**: nothing in the first MB's function table -- trusted or
suspect -- shows genuine evidence of code reaching past
`0x80171000`. Combined with rounds 14-15's findings (the suspicious
regions were RSP microcode, a dispatch data table, and plain asset data,
not further code), the most likely explanation is simply that this game's
actual CPU code footprint mostly fits in the first automatically-loaded
MB, with the remaining ~7MB being predominantly assets (textures, audio,
level data) -- not proof, but the working hypothesis until the rest of the
ROM is actually scanned. That scan -- extending the same corrected-header
splat pass past `0x101000` -- is the natural next step now that this
question has a real answer instead of an open loop.

## 2026-09-27, round 15: found a real dispatch-table data structure inside round 14's "suspect" pile; it's the first concrete trace of the message/event dispatcher the 2026-09-19 screenshots hypothesized

Looked closer at round 14's 123 suspect entries rather than treating them
as uniformly bad. The small ones (many exactly `0x20` bytes) turned out to
be a different problem entirely: not gap-guessed code, but a **real data
table misread as a run of tiny functions**. Dumping the raw words at e.g.
`0x8011A280` shows values like `0x80116E80`, `0x80117DDC`,
`0x8011A8DC` -- valid pointers into our own known function range, sitting
as plain data -- interleaved with what my `j`/`jal` opcode scanner
mistook for branch instructions (a data word starting with byte `0x0A`
has the same top-6-bit pattern as a real `j` opcode, by coincidence).

Mapped the actual extent: `0x80118900`-`0x8011B300` (~10.5KB) is ~37%
in-range pointers, consistent with a structured table (pointer/pointer/
flag/zero-style entries) rather than code. A dense, pure 52-pointer run
within it (`0x8011B1A4`-`0x8011B274`) alternates between two tight address
clusters -- `~0x8011A8xx` and `~0x80116Exx`/`0x80116Fxx` -- repeating with
minor variation, which reads like a genuine state-machine/dispatch table
(pairs of e.g. condition-check and action function pointers). This is the
first *concrete, address-level* trace of the "message/event dispatcher"
pattern the 2026-09-19 screenshot session hypothesized from Ghidra's
decompiler view, rather than just a plausible-sounding read of one
function's C-level logic.

**Still doesn't show code reaching outside the first MB**: every pointer
found in this table stays within the known `0x80071000`-`0x80171000`
segment. Moved the 52 addresses this table covers out of the suspect pile
into `syms/battletanx_ga_data_table_0x8011a8.txt` (documented as data, not
carried in the function symbol table at all -- distinct treatment from
round 14's RSP-microcode exclusions, since this is genuine data rather
than a different instruction set). 71 suspects remain genuinely
unclassified -- likely still a mix of real gap-guessed code and more
undiscovered data tables, not yet sorted.

**Where this leaves the "does anything call outside the first MB"
question**: still no confirmed evidence either way. Of the original 123
suspects, 52 are now explained as this data table (in-range) and the
`rspbootTextStart` region as RSP microcode (round 14). The remaining 71
are the only place such evidence could still be hiding, and they haven't
been individually resolved.

## 2026-09-27, round 14: sanity-checked round 13's symbol table -- found and removed 123 gap-guess artifacts, confirmed round 9's RSP microcode hypothesis

Before extending the scan past the first MB, checked whether any code in
round 13's function list calls out beyond the segment (`0x80071000`-
`0x80171000`) -- if the whole game's code fit in the first MB, there'd be
nothing left to chase. Decoding `j`/`jal` directly from raw ROM bytes
within each known function's byte range (not from spimdisasm's text
output, which renders this whole run as raw `.word` throughout -- a
rendering-confidence quirk unrelated to whether the underlying label/
address data is correct, confirmed by re-deriving the exact same 1509
boundaries from it a second time) found real problems, not real overlay
leads:

- `rspbootTextStart` (n64sym's own name!) is full of `j`/`jal`-shaped
  words with nonsensical targets (`0x8c000000`, `0x84001xxx`, ...) --
  because it's genuinely RSP microcode, a different instruction set
  entirely, not CPU code. This **confirms round 9's original hypothesis**
  about this region, which round 11-12 had provisionally walked back after
  finding it densely function-packed under the corrected header. Round
  9 was right about *what* it is; round 10-12 were right that it's
  legitimately resident (both can be true).
- 123 other entries (mostly large `func_XXXXXXXX` placeholders, 0x620-
  0x16F0 bytes each, clustered `0x80118000`-`0x80153000`, plus two n64sym
  *data* symbols wrongly carried as functions -- `__osCurrentTime`,
  `__osTimerList_80134D00`, libultra state variables, not code) show the
  same garbage-jump signature. These are gap-guess artifacts: not enough
  known boundaries in that stretch for splat to have sub-divided it
  correctly, so each absorbed neighboring microcode/data/unfound-function
  bytes into one oversized "function."

Pulled all 123 out to `syms/battletanx_ga_funcs_suspect.txt` rather than
leave them in the trusted table -- N64Recomp would eventually choke trying
to recompile RSP microcode or data as CPU code. Regenerated
`BattleTanxGASyms/battletanxga.us.rev0.syms.toml` with the remaining 1321
entries only (still not independently verified one-by-one, but at least
self-consistent -- every entry's own body only jumps within the segment).

**Real answer to the original question**: after excluding the known-bad
123, the remaining functions collectively contain zero calls leaving the
first-MB segment. Some of what's *in* the suspect list might still reach
outside the segment once properly re-split (can't tell with garbage
boundaries) -- so this doesn't yet prove the whole game fits in 1MB, but
it does mean there's no clean evidence otherwise either. Re-splitting the
suspect region properly (probably needs bounded sub-probing like round 8
did, now under the correct header) would settle it either way, and is
higher-priority than blindly extending the scan into unexplored ROM.

## 2026-09-27, round 13: a real, sized symbol table for the first MB -- BattleTanxGASyms/battletanxga.us.rev0.syms.toml now has actual content

Merged round 11's 1310-function scan with n64sym's ~480 name matches
(preferring the real name where both cover the same address; 20 name
collisions where n64sym matched the same function twice at different
addresses, disambiguated with an address suffix), filtered to the 1509
entries that fall inside the scanned segment (`0x80071000`-`0x80171000`;
52 matches -- fixed low-memory OS state like `osTvType`, plus a few past
the first MB -- saved separately in
`syms/battletanx_ga.symbol_addrs_outofrange.txt` for later), and fed the
result back into splat as `symbol_addrs_path` seed points.

Took three tries to get the run itself right (splat's symbol file format
rejects `#` comments outright; a duplicate name from two n64sym matches
needed disambiguating; two overlapping background invocations sharing one
log path raced and produced a corrupted-looking "complete" log while the
real job was still running for another 8+ minutes -- killed the stray and
reran clean with a fresh log path). Once it ran cleanly: all 1509 seeds
got individual labels with correct sizes (computed from the gap to the
next known boundary), 430 with n64sym's real name instead of a
`func_XXXXXXXX` placeholder.

Split the result into 1444 likely-code entries and 65 data-shaped ones
(`_rodata_`/`_bss_`/`D_`/`jtbl_`-style names, filtered out by pattern --
N64Recomp's `functions` array should only ever list actual code, not
data, or it'll try to recompile rodata as MIPS instructions). The 1444
code entries are now in `BattleTanxGASyms/battletanxga.us.rev0.syms.toml`,
in the actual format N64Recomp expects -- the first time this file has
had real content instead of being an empty placeholder.

**Caveats, spelled out in the file's own header**: sizes are gap-to-next-
known-symbol, not confirmed function ends -- an unfound real boundary
between two known symbols would make the earlier one's listed size too
large. Names ending `_text_XXXX` mark an n64sym signature match at an
offset *inside* a larger function, not necessarily a real separate
function start. Still only covers the first MB (`1/8` of the ROM). Treat
this as a strong first pass, not a verified split -- the next real step
(beyond extending coverage past the first MB) is spot-checking a sample of
these against real disassembly the way round 8/10 did for individual
functions, now that doing so isn't fighting a wrong header.

## 2026-09-27, round 12: confirmed -- the overlay mystery was entirely the wrong header. There is no overlay system here (at least not in the first MB).

Round 11's queued corrected-header scan finished: a single splat pass over
the full first MB (ROM `0x1000`-`0x101000`) recovered **1310 real function
boundaries** via spimdisasm re-syncing, running continuously from the crt0
entry (`0x80071000`) through to `0x8016FC5C` -- past both the old "overlay
wall" and the full "overlay blob" range with no gap, no renewed swallow,
nothing resembling a wall at all.

Checked function density specifically in the two ranges this entire
investigation has spent the most effort on:

| Region | Functions | Density |
|---|---|---|
| Old "overlay wall" (`0x80105000`-`0x80106500`) | 18 | 3.43/KB |
| `OverlayScan6`'s claimed "overlay blob" (`0x800F8000`-`0x80112000`) | 302 | 2.90/KB |
| Whole scanned window (average) | 1310 | 1.28/KB |

Both "mystery" regions are **denser** with clean function boundaries than
the scan's own average -- the opposite of what non-code/garbage data would
look like. There is no overlay wall, no overlay blob, no custom
per-object-type loading slot at `0x800F81CC`. Every round-7-through-9
finding framed around "why does this region look like garbage" was
answering a question created entirely by scanning the wrong ROM bytes.
This also retroactively explains why `OverlayScan1`-`6` (2026-09-19,
Ghidra) never found a loader despite exhaustively searching for one
(direct calls, stored pointers, register-loaded indirect calls, hardware
DMA register use): there wasn't one to find in that range. Their own
Ghidra project may have had a comparable mapping issue for this address
range, or simply never got a working disassembly of it at all -- either
way, "no loader found" was the correct result, just not for the reason
anyone thought at the time.

**Saved**: the full 1310-function list is now in
`syms/battletanx_ga_funcs_round11.txt` (vram addresses only, no sizes yet
-- next real splat pass should use these as seed points via
`symbol_addrs_path` to get a properly bounded, per-function split instead
of one giant swallowed file). This is the first genuinely trustworthy,
broad function-boundary dataset this project has produced.

**Reframing what's actually left to do**, now that the phantom is cleared:
this project doesn't have a special overlay-loader mystery to solve. It
has the completely ordinary (if large) task any from-scratch N64 recomp
has: turn 1310 anonymous `func_XXXXXXXX` addresses into a real symbol
table (start + size + eventually names), find the actual entrypoint/boot
sequence details needed for N64Recomp's config (stubs, instruction
patches, stock-runtime compat shims -- see `PROGRESS.md`), and only then
start standing up the N64Recomp build proper. Round 11's DMA-registers
finding (PI hardware DMA is real and used ~59 places) remains true and
useful independent of the overlay question -- osPiStartDma-family calls
are ordinary and expected in any N64 game, not evidence of anything
exotic.

## 2026-09-27, round 11: the "overlay" mystery itself may be a phantom -- two more pieces of convergent evidence

Following up on round 10's header fix. `OverlayScan6.java` (never actually
run, but its file header documents what `OverlayScan1-5` already found)
places "the overlay blob" this whole investigation has been hunting a
loader for at **VRAM `0x800F8000`-`0x80112000`** -- which is, almost
exactly, the range round 9's n64sym scan identified as ordinary resident
libultra: `rspbootTextStart`, the `Mus*`/`al*` audio library, `osViBlack`,
`guMtxIdent`, `memcpy`, `sqrtf`, `osStartThread`, dozens more, all with
clean signature matches under the corrected header. If that whole range is
just the normal OS library (which round 10 already directly byte-verified
for part of it -- `__osDisableInt`/`__osRestoreInt`), there was never
custom game code there needing a loader in the first place. Worth treating
"there's a custom overlay system in this game" itself as unconfirmed again,
not just the specific addresses examined so far.

**Second, independent thread: re-checked the "DMA hardware registers are
confirmed unused" claim from the 2026-09-19 entry**, since `OverlayScan6`'s
own file header repeats it as settled ("already confirmed the four real
N64 hardware DMA-trigger registers... have ZERO references anywhere in
this ROM"). Wrote a from-scratch, mapping-independent scanner (works
directly on raw ROM bytes, no header assumption needed) for `lui`+`ori`/
`addiu` pairs constructing a full 32-bit address, mirroring
`OverlayScan6`'s own technique. Result matched their claim exactly at
first: zero hits for `PI_DRAM_ADDR`/`PI_CART_ADDR`/`PI_RD_LEN`/`PI_WR_LEN`
(the four DMA-trigger registers), five hits for `PI_STATUS` alone (the
polling register, not a trigger).

But then checked for just a bare `lui $reg, 0xA460` (a PI-register-space
base pointer), **without** requiring an immediate second instruction
completing the same register into one specific address -- and found **59**
occurrences across the ROM, clustered in groups (e.g. seven around rom
`0x4D0`-`0x6F8`, several around `0x95368`-`0x961F4`). This is exactly what
compiled code looks like when it loads a PI-register-block base pointer
once (`lui $t0, 0xA460`) and then hits `PI_DRAM_ADDR`/`CART_ADDR`/`RD_LEN`/
`WR_LEN` via small fixed offsets from that one register (`sw $v0,
0x0($t0)` / `sw $v1, 0x4($t0)`, etc.) -- a pattern the original
lui+ori-pair search (both `OverlayScan6`'s and my own first attempt) is
structurally blind to, since no single instruction pair completes a full
address for those specific registers. **The "DMA is confirmed unused"
conclusion looks like a false negative from a search technique that only
checked one addressing pattern, not an actual absence.** Real PI hardware
DMA is very likely used somewhere in this game after all (consistent with
this ROM's OS library including `osPiStartDma`/`osEPiStartDma`/
`osPiRawStartDma`, all real per round 9's n64sym scan) -- which reopens
the possibility that ordinary `osPiStartDma`-style loading, not an exotic
KSEG1 read-loop, is how any real overlay/asset system here works, if one
exists at all.

**Queued**: a corrected-header splat scan of the full first MB is running
(background, started this round) to get a real function-boundary map like
round 8 tried to build, but on the right bytes this time -- results not in
as of this entry. Once it lands, the actual next step is tracing
`func_8009ED9C`'s real call graph under the corrected header and checking,
address by address, whether any of those `lui $reg, 0xA460` sites sit
inside code that's actually reachable from the game's main loop (as
opposed to, say, buried inside seldom-hit save/EEPROM code) -- that's what
would distinguish "the game uses ordinary PI DMA for something mundane"
from "this is how levels/assets get loaded."

## 2026-09-27, round 10: the ROM-to-RAM mapping every prior round used was wrong -- found and fixed

**This is the most important entry in this file.** Every specific ROM
file-offset claim in every entry below (main_probe's "confirmed 19KB
block," the "overlay wall," `SUB_80087570`'s trampoline, everything in
`syms/screenshot_recovered_funcs.txt`) was computed with the wrong
rom<->vram formula. The *vram* addresses and the reasoning about what
functions call what are mostly unaffected (they came from Ghidra
screenshots or from `jal`/`j` instruction encodings, neither of which
depends on this formula) -- what's wrong is specifically "which ROM file
offset holds the bytes for vram X," which is exactly the thing splat needs
right to disassemble anything correctly. See `syms/rom_info.md` for the
corrected formula and `tools/splat.yaml` for the fixed segment config.

**How this surfaced**: round 9's n64sym scan (built while checking the
reference project the owner pointed at) returned matches like `__osDisableInt
= 0x80105DB0` -- the exact vram address round 7 had already probed and
called "texture-like data, an overlay slot." Rather than trust either
tool, checked the raw ROM bytes directly:

- At the old-header rom offset for `0x80105DB0` (`vram - 0x7FFFF400` =
  `0x1069B0`, what round 7 and round 8 both probed): genuinely garbage --
  `33333335 6BCDF677 77888AAC ...`, the same repeating-nibble pattern
  round 7 originally flagged. Round 7 wasn't wrong that this specific spot
  is garbage.
- At `vram - 0x80070000` = `0x95DB0` instead: `40086000 2401FFFE 01014824
  40896000 31020001 00000000 03E00008 00000000` -- `mfc0 $t0,$12 / addiu
  $at,$zero,-2 / and $t1,$t0,$at / mtc0 $t1,$12 / andi $v0,$t0,1 / nop /
  jr $ra / nop`. That's not a plausible-looking coincidence; it's the
  textbook compiled form of `__osDisableInt`, instruction-for-instruction.
  `0x80105DD0` (`__osRestoreInt`) matches just as exactly at the
  corresponding offset under the same header.

Where `0x80070000` comes from: `shygoo/n64sym`'s own source
(`src/n64sym.cpp:140`) computes ROM-mode header displacement as
`entryPoint - 0x1000`, reading `entryPoint` from the ROM header itself
(`0x80071000` here, per `syms/rom_info.md` -- not assumed). This game
apparently doesn't use the "boot loads to a fixed 0x80000400" convention
every round of this investigation (including the 2026-09-18 entry that
found the original "crt0 stub") assumed without checking against the
ROM's own header field.

**Closing the loop -- re-examined the crt0 stub itself**: the exact same
physical bytes at rom `0x1000` that round 1/2 originally read (stack
setup, a BSS-clear loop, then `jal 0x8009ED9C`) decode identically under
either header, since none of that depends on the rom<->vram formula --
only the *label* attached to them changes. Under the corrected header
those bytes are `lui $sp,0x8022 / addiu $sp,$sp,-0x1F48` (`$sp =
0x8021E0B8`), a BSS-clear loop for `0x80127E30`-`0x803B17B0`, then `jal
0x8009ED9C` -- and **that address's own first call, under the corrected
header, resolves to `osInitialize`** (vram `0x80105B10`, matching n64sym's
match for that address exactly). A very-first-boot-function calling
`osInitialize` immediately is exactly what should happen; under the old
header this same crt0 is still real (round 1/2 read it correctly), but
its label was wrong -- it genuinely runs at vram `0x80071000`, this ROM's
declared entry point, not `0x80000400`.

**Scale check**: a broad splat scan of the first 320KB under the corrected
header recovered 526 real function boundaries (spimdisasm re-syncing
throughout) -- meaningfully denser than the ~1136-in-~1MB the old header
produced, consistent with the corrected header actually being right rather
than both being comparably-accidental.

**What this means for everything else in this file**: round 7's "overlay
wall" at `func_80105DB0`/`func_801055CC`/`func_80105DD0` is resolved --
there was no overlay mystery there, splat was just being pointed at the
wrong bytes the whole time. Round 8's specific findings about
`SUB_80087570`, `func_800F81CC`, the object-pool functions, etc. all need
to be re-derived from scratch under the corrected header before being
trusted -- they may still turn out to be roughly right (the *vram*
addresses came from Ghidra, independent of this bug), but their content
was read from the wrong bytes, so treat every specific claim about what's
*at* those addresses as unconfirmed again. `syms/screenshot_recovered_funcs.txt`
carries a warning to this effect now.

**Next step**: redo round 8's bounded-probe methodology under
`tools/splat.yaml`'s now-corrected `resident` segment, starting with the
genuinely still-open question -- what does `func_8009ED9C` (now confirmed
to really be the game's first substantial function) actually do, and does
tracing its real call graph (not the wrong-header one) lead anywhere near
an actual overlay/asset-loading mechanism this time.

## 2026-09-27, round 9: checked a reference project the owner pointed at -- a real methodology gap, and the right splat feature for the overlay slot

the owner pointed at
[RevoSucks/BMHeroRecomp](https://github.com/RevoSucks/BMHeroRecomp)
(Bomberman Hero) as an example of this toolchain done well. That, and the
question of where function names could come from at all, led somewhere
more useful than borrowing names: standard libultra/libc names in projects
like this are auto-identified by a signature-matching *tool*, not found by
hand.

**Found and built that tool: `n64sym`** (https://github.com/shygoo/n64sym).
Ships a built-in signature database covering OS 2.0c through 2.0L
`libultra`/`libgultra`/`libleo`/`libnos`/audio libraries, matches them
against a ROM by compiled-instruction signature (tolerant of relocations),
and can emit results directly in splat's `symbol_addrs.txt` format. Built
cleanly in this sandbox (`make n64sym`, plain g++/make, no special
dependencies) and kicked off a thorough scan
(`n64sym rom/battletanx_ga_usa.z64 -s -t -f splat -o ...`) against the GA
ROM -- if this finds real matches, it should identify a good chunk of GA's
own libultra surface automatically. Results not in yet as of this entry; check the next one.

**BMHeroRecomp turned out to be a bigger methodological finding than
expected: it's not a from-scratch reverse-engineering effort at all.**
It's built on top of an existing, separate **full matching decompilation**
project, [bomberhackers/bmhero](https://github.com/bomberhackers/bmhero)
(splat + `asm-differ`, the standard N64 decomp workflow -- rewrite each
function in C until it compiles back to byte-identical machine code),
and only uses that decomp's headers/function definitions where needed for
patches. That's a fundamentally stronger foundation than anything possible
here: **no decompilation project exists for BattleTanx: Global Assault**
(confirmed by the 2026-09-18 entry's own README research, and nothing
found since contradicts that). So this project is necessarily doing the
harder, lower-rigor tier of recomp (address+size symbols only, no
matching decomp behind it) -- which is a real, previously-shipped
approach, just slower and more error-prone without a full decomp's
byte-level verification to catch mistakes. Worth being upfront about that
gap rather than implying this project has BMHeroRecomp-level rigor.

**The concretely useful part**: bomberhackers/bmhero's `splat.yaml` shows
the correct splat feature for exactly the "fixed VRAM slot with swappable
content" pattern round 8 (below) found for GA at `~0x800F81CC`:
`exclusive_ram_id: overlay`. Multiple segments, each with a different ROM
`start` but the *same* `vram`, tagged with a shared `exclusive_ram_id`,
tell splat these are mutually-exclusive overlays sharing one VRAM window.
Bomberman Hero has 59 such overlay segments across 8 distinct VRAM slots
(the largest hosting 36 different overlays -- almost certainly one per
level or actor type). This is the right target shape for GA's own
`splat.yaml` once the loader/mapping table is found (round 8's queued next
step: trace what writes into the `800F81CC` slot) -- convert whatever
table is found into one `exclusive_ram_id: overlay` group per distinct
VRAM destination, matching this pattern rather than inventing a new one.

## 2026-09-27, round 8: verified the transcribed leads directly against the ROM -- mixed results, but a real structural finding

Went back to the ROM with splat/spimdisasm (confirmed working in this
sandbox per round 7 below) to directly verify the addresses transcribed
from screenshots in the entry below, rather than trusting the transcription.
Method: bind small splat segments exactly at each address of interest
(same technique round 3 originally used for `main_probe`), since the whole
first-MB region swallows into one giant unreturning blob otherwise --
confirmed again this round (scanning ROM `0x1000`-`0x1061CC` as one
segment recovered 1136 real function boundaries via spimdisasm re-syncing
partway through, but a ~455KB span from `0x8000859C` never re-synced and
had to be probed individually).

**Corrections to the 2026-09-19 transcription** (my own transcription
error, not the original session's -- I conflated an instruction's address
with its enclosing function's address when reading the screenshot):
`0x8002D40C` and `0x8002D4DC` are not function starts. They're a `jal` and
an epilogue instruction respectively, inside two unrelated, ordinary
vector-math functions: `func_8002D3AC` (distance/normalize: `sqrt(x^2+y^2)`
then divide) and `func_8002D468` (accumulate a delta into a stored
position: `pos += delta`). Likewise `func_80027DF0` is real and matches
its transcribed address exactly, but its actual content -- iterating
`D_80216FD0`, decrementing counters, calling `func_80107F10`/
`func_80108078`/`func_8010F6D0` -- reads like generic scheduler/thread
queue cleanup, nothing to do with the asset table (`DAT_800a3b14`) the
transcription associated it with. Net effect: the specific claim "these
call sites read the asset table" doesn't hold up for these three
addresses. `FUN_80048EB0` *did* verify correctly -- it genuinely calls
`func_800F80E8` (see below), matching the transcription exactly.

**What's confirmed real and matches** (all read directly off clean,
individually-bounded splat output, not transcribed):
- `func_80087570` -- confirmed real, exactly as transcribed. But its
  entire body is just `j func_800F81CC` with `sw $v0, 0x0($a2)` in the
  delay slot: a 2-instruction tail-call trampoline, not a "distance
  check" itself.
- `func_80087A80` -- allocates a slot from a 592-byte-stride table
  (`D_80235F00`, indexed by an 8-bit type tag), fills it from another
  object's position fields, and stamps it with the current frame counter
  (`D_8021945C`) at offset `0x2C`. One type value (`0x7F`) short-circuits
  with `j func_800F8700` instead. Reads like an object/effect pool
  allocator.
- `func_80087EF0` -- reads that same `0x2C`-offset frame stamp, computes
  `D_8021945C - stamp`, and compares against `0x1E` (30) before calling
  `func_800AD14C` with args from offsets `0xC`/`0x10`/`0x24` of the
  record. **This matches `FUN_80087eac` from the uploaded `dec1.txt`
  almost exactly** (same `func_0x800ad14c` call, same `+0xc`/`+0x10`/
  `+0x24`/`+0x2c` offsets, same 30-frame-style threshold pattern) --
  they're sibling functions on the same object-record layout. Read
  together, this is an object/effect spawn-and-cooldown system: allocate
  a slot, stamp its spawn frame, later check elapsed frames before acting
  on it. "Distance-gated" in the 2026-09-19 entry's framing was most
  likely describing this frame-age gate, not a ROM/overlay distance --
  **the "loader entry point" read on `SUB_80087570` looks like a wrong
  turn**, not the overlay mechanism.

**The actual structural finding this round**: followed `func_80087570`'s
tail-jump to its target, `func_800F81CC`. It's **not valid code** -- it
disassembles to the same kind of dense, repeating-nibble garbage
(`0x4A534211`, `0x5AD75AD7`, `0x52955295`, ...) that round 7 originally
found at the `probe_105cc`/`probe_105db` "overlay wall" addresses, plus a
long run of zero-padding. Same for `func_800F8700`, the fallback target
`func_80087A80` jumps to for type `0x7F`. **Both addresses are still well
inside the first automatically-loaded MB** (`0x800F81CC`, `0x800F8700` <<
`0x80100400`), which the 2026-09-27 (round 7) entry below hadn't
anticipated -- that entry's "past the 1MB boundary" framing for the
overlay wall doesn't hold here. The more precise picture: there's a fixed
VRAM code slot around `0x800F81CC`-`0x800F87xx` that legitimately holds
non-code data most of the time and gets overlay-loaded with real,
per-object-type handler code at runtime, with stable call-through points
(`func_80087570`, the `func_800F8700` fallback) that always exist and
just jump into whatever's currently loaded there. This is a materially
different (and more specific) theory than either "overlay slots only
exist past 1MB" (round 7) or "DMA is unused, it's a KSEG1 read loop"
(2026-09-19 entry) -- it doesn't resolve the open DMA-vs-no-DMA
contradiction from that entry, but it does explain why a fixed, frequently
-called address can be garbage at one moment (as found here) and real code
at another (as the `dec1.txt`/`ss.txt` decompiles, presumably captured
while something legitimate *was* loaded there, suggest).

**Not yet done**: `func_80087A80`'s type-indexed table (`D_80235F00`,
592-byte stride) is the natural next place to look for how a type maps to
what gets loaded into the `800F81CC` slot -- haven't traced what writes to
that VRAM range yet, which is the actual loader.

## 2026-09-19 (transcribed 2026-09-27): recovered findings from screenshots -- a real overlay/asset table, and a direct link to the "wall" functions

**This entire section was reconstructed from screenshots** the owner uploaded to
this repo (`memorymap.png`, `scree2/4/5/6.png`, `screenpart.png`, `1.png`,
`3.png`, `4.png`, `new1/2/3/34/345.png`, and others), not from any file.
They show a Ghidra session (project `globalrecomp`, imported successfully
with the N64 loader by Warranty Voider -- MIPS:BE:64:64-32addr, o32,
Ghidra 12.1.2) and, in the `new*.png` files, a chat with a Claude Code
session on the owner's own machine driving that Ghidra session interactively,
timestamped the morning of 2026-09-19 -- i.e. **after** the 2026-09-18
entry below, and with real progress that entry doesn't mention. That
session said more than once that it was writing its findings into
`STATUS.md` as it went; that version of the file was never uploaded here,
only these screenshots were, so this section is a best-effort reconstruction
of what it must have said. Treat the addresses/values below as read off
screenshots, not verified against the ROM directly.

**Confirmed real, non-splat-block functions found via Ghidra's own
analysis** (separate from -- and in some cases earlier in VRAM than -- the
19KB block splat confirmed on 2026-09-18):

- `FUN_80007078` (VRAM `0x80007078`) -- calls `FUN_80078e34` and
  `FUN_80078e40`. Real, clean code, well before the splat-confirmed block.
- A cluster of functions (`FUN_80095470`, `FUN_80095b68`, `FUN_80095b90`,
  `FUN_80095cf0`, `FUN_8009c9c0`, `FUN_8009ca10`, `FUN_8009cb40`,
  `FUN_8009cc20`, and more -- 20+ total per Ghidra's own xref list) that
  all read or write `PI_STATUS` (the real N64 Peripheral Interface DMA
  status register, `0xA4600010`). `FUN_80095b68` decompiles cleanly:
  ```c
  void FUN_80095b68(void) {
      do {} while ((PI_STATUS & 3) != 0);   // wait for PI DMA/IO idle
      uStack00000018 = PI_STATUS;
      ASIC_BM_STATUS = *(undefined4 *)(in_stack_0000001c + 0x10);
      FUN_801067fc();
      PI_STATUS = 2;                         // clear/ack
      DAT_80126e60 = DAT_80126e60 | 0x100401;
  }
  ```
  This is a textbook PI-DMA wait/kick routine -- real hardware DMA *is*
  used somewhere in this game, contrary to the "DMA unused" note below.
  Reconciling that contradiction is unresolved (see "Open contradiction").
- **`FUN_80095470` calls `FUN_80105dd0` directly** -- one of the three
  "overlay wall" functions from the 2026-09-18 entry
  (`func_801055CC`/`func_80105DB0`/`func_80105DD0` there, same addresses,
  Ghidra's auto-naming just capitalizes differently). This is the first
  real evidence connecting the wall functions to the PI/DMA status-handling
  code, rather than just being called blind from `func_8009ED9C` as the
  2026-09-27 entry above found.
- `FUN_8009f3b4`: checks flag `DAT_80126ed0`, conditionally calls
  `FUN_80110750` and clears the flag.
- **`FUN_80110750` and `FUN_800f80e8` both fail to decompile** -- Ghidra
  reports "Control flow encountered bad instruction data" and falls
  through to `halt_baddata()`. Cross-referenced from `FUN_8009f3b4`,
  `FUN_80048eb0`, and `FUN_80087664`. These read exactly like the "overlay
  slot" symptom from the 2026-09-18 entry (garbage at the naive address),
  but now with real, confirmed callers instead of just a bare `jal` in
  isolation.
- `FUN_800923b0`: calls `FUN_80105db0()` (another wall function, no args),
  stores the result, and compares it against an internal ROM header
  pointer -- reads like a "re-initialize if the header pointer changed"
  guard, i.e. more real control flow built around the wall functions.

**The actual overlay/asset table, found by address, not guessed:**
tightly packed 8-byte entries of `{ uint32 size; uint32 romAddr; }`
starting at `DAT_800a3b14` (values noted: size `0x0000349B` + a romAddr
around `0x8059xxxx`, size `0x00000AAC`, size `0x00000970`, and more -- a
couple KB to ~20KB each, i.e. **individual asset chunks, not one big
overlay blob**). Real Ghidra xrefs, not guesses:
- `DAT_800a3b14` read by `FUN_8002d4dc` (at ROM/ref `0x80028240`)
- `DAT_800a3b1c` / `DAT_800a3b2c` read by `FUN_8002d40c` (at
  `0x80026d20` / `0x80026d24`)
- `PTR_DAT_800a3b38` / `DAT_800a3b3c` read by `FUN_80027df1`

The working theory in that thread: each call site loads one specific known
asset by passing its `(size, romAddr)` pair into a **shared copy/decompress
routine**, and that shared routine -- not any of these specific call sites
-- is the real target, since it's very likely the same primitive the
overlay loader itself uses.

**A jump-table misdecoding theory for the "bad instruction data" crashes**:
`FUN_80087570` (also referred to as the "distance-check / loader entry
point" -- see below) has an unresolved register-indirect jump (`jr $reg`)
right after what looks like a critical-section guard
(`getCopReg(2, 0x3010)` / `getCopReg(2, 0x300e)`). Ghidra doesn't
recognize the case-address table this jump presumably reads from as data,
so it tries to disassemble those bytes as instructions and produces
exactly the "Unimplemented instruction" / "bad instruction data" garbage
seen at `FUN_80110750`, `FUN_800f80e8`, and `FUN_80087570` itself. If
right, the fix is marking those byte spans as data instead of code, not
finding a DMA loader.

**A dispatcher lead pointing at the real activation code**: a
message/event dispatcher (a common N64-era pattern -- one function fielding
many per-object event IDs) has a case that calls three functions back to
back: `SUB_80087570` (the distance-gated loader entry point being traced),
then `SUB_80087ef0`, then `SUB_80087a80`. The latter two hadn't shown up
before that point and were flagged as strong candidates for the code that
actually performs the overlay copy/activation, since `SUB_80087570` itself
only looked like a distance check plus a call onward.

**Open contradiction, unresolved**: that thread stated "the actual DMA
hardware registers are confirmed unused anywhere in this ROM, so the real
overlay copy is almost certainly a plain software loop reading straight
from the memory-mapped cartridge space (`0xB0xxxxxx`, direct-mapped per
Ghidra's own memory map, no DMA controller involved) rather than a
hardware-triggered transfer." That directly conflicts with the confirmed
`PI_STATUS`-using functions above, which unambiguously do use real PI DMA
registers. Possible reconciliations, neither confirmed: (a) that claim was
scoped to the specific asset-table loader being traced at the time, while
PI DMA is genuinely used elsewhere (e.g. controller pak / EEPROM save
access, matching `patches/README.md`'s boot-race note about `osContInit`),
or (b) the claim needs re-checking against `FUN_80095b68`/`FUN_80095470`
directly. Worth resolving before trusting either theory fully.

**Queued next steps in that thread** (not yet done, per the screenshots):
decompile `SUB_80087ef0`, `SUB_80087a80`, `FUN_8002d40c`, `FUN_8002d4dc`,
and `FUN_80027df1`; and fix the `FUN_80087570` jump table by marking the
misread span as data.

**Also recovered, likely unrelated to the overlay question**:
`FUN_800a1b80` and neighbors look like a `%`-escape string formatter
(printf-style); `FUN_80048eb0` parses a byte-packed, `\x02`-terminated
value out of `DAT_80219590`/`91`/`92`, reading like a compressed
command/animation-list decoder. Both are real, confirmed code, just not
obviously part of the loading path.

## 2026-09-27: splat now runs in a cloud sandbox; the "overlay wall" is probably not overlays

Picked up the prior scaffold and analysis (uploaded by the owner to this repo's
`main` branch as archives) and continued from where the 2026-09-18 entry
left off.

**The PyPI/npm/crates.io block from the previous entry is not universal.**
In this session, `pip install splat64[mips]` (which pulls in `spimdisasm`
and `rabbitizer`, splat's real dependency chain) worked with no issues,
after two packaging speed bumps: `pylibyaml`/`intervaltree`'s legacy
`setup.py` fails to build under a too-new `setuptools` (`AttributeError:
install_layout`) unless you pin `setuptools<60` in a venv first, and the
plain `pip install splat64` alone leaves `spimdisasm`/`rabbitizer`/`n64img`
unresolved even though splat needs them at import time -- `splat64[mips]`
pulls the full set. Once installed, `python3 -m splat split tools/splat.yaml`
ran cleanly and reproduced the confirmed 19KB resident block
(`0x9F99C`-`0xA449C` ROM, VRAM `0x8009ED9C`-`0x800A389C`) from the
2026-09-18 entry exactly, plus function-split suggestions splat had never
gotten to run before.

**Read `func_8009ED9C` in full** (the very first function `crt0` calls, and
per the round-6 findings the first instruction of the confirmed resident
block). It:

- Wraps its body in a call to `func_80105DB0` (return value kept in `$s0`)
  at the top, and `func_80105DD0` (called with that same value in `$a0`) at
  the very bottom -- a plain acquire/release or begin/end pair, not
  something that reads like a DMA kickoff.
- In between, does list/queue-style manipulation on two globals,
  `D_80126EF0` and `D_80126EE8` -- consistent with the "list-traversal/
  dispatch logic" read from the round-3 notes.
- Also calls `func_80110EE0` and `func_801056CC` in passing, both similarly
  unconditional.

**Why this matters**: `func_80105DB0`, `func_801055CC`, `func_80105DD0` and
`func_80110EE0` all sit at VRAM addresses past `0x80100400` -- the edge of
the ~1 MiB block the N64's IPL3 bootcode loads automatically for the
standard CIC chips (6101/6102/7101/7102), which is also, not coincidentally,
almost exactly where the confirmed-clean resident block ends
(`0x800A389C`). Code past that boundary normally has to be DMA'd in
explicitly by the game before first use. But here, `func_80105DB0` is
called completely unconditionally in the first few instructions of the
*first function the game ever runs* -- and `crt0` itself is only 14
instructions (set `$sp`, clear BSS, `jal 0x8009ED9C`), leaving no room for
a loader call before that. That's hard to reconcile with "this is a
runtime-loaded overlay slot," which was the working theory in the
2026-09-18 entry after round 7 found texture-like garbage at the naive
linear ROM offset for these addresses.

Checked one alternative explanation and ruled it out: if there were a
static jump/overlay table listing these functions' real ROM locations as
raw data words, the literal 4-byte big-endian value for their VRAM address
(e.g. `80 10 5D B0`) ought to show up somewhere in the ROM as data. It
doesn't -- not for any of `func_80105DB0`, `func_801055CC`,
`func_80105DD0`, `func_80110EE0`, `func_801056CC`, or even `func_8009ED9C`
itself (checked all six against the full 8 MiB ROM). That's expected for
plain `jal` call sites (the encoding doesn't carry a full 32-bit address),
so it doesn't disprove an overlay table, but it does rule out "there's an
easy-to-find table of raw pointers to grep for."

**Leading hypothesis now**: the simple `rom_offset = vram - 0x7FFFF400`
mapping that correctly located the confirmed 19KB block probably just
stops applying past that block for a structural reason -- padding, a
second linked segment, or a non-contiguous section layout the linker
produced -- rather than these specifically being demand-loaded overlays.
Round 7's "texture-like data" finding at the naive offset would then mean
"wrong offset," not "not code." This doesn't yet rule the overlay theory
back in either; it's genuinely unresolved.

**Not attempted this round**: downloading and running Ghidra headless
against `tools/OverlayScan6.java` (the script from 2026-09-18, written for
exactly this search). Java 21 and network access are both available in
this sandbox, so it's likely feasible here too, but pulling down a Ghidra
distribution is a bigger, slower step worth checking with the owner about
before spending the time.

### Consolidated into the repo this round

- `syms/rom_info.md`, `syms/undefined_funcs_auto.txt`,
  `syms/undefined_syms_auto.txt`, `tools/*.py`, `tools/OverlayScan6.java`,
  `tools/splat.yaml`, `battletanx_ga.ld`, `src_probes/*.c` (renamed from
  `src/` to avoid colliding with the N64Recomp-style `src/` this repo also
  has, from an earlier, more N64Recomp-build-centric scaffolding pass done
  in parallel -- see below) -- all from the 2026-09-18 upload.
- `tools/symbols_to_n64recomp_toml.py` -- new. Converts a Ghidra CSV export
  or a splat-style `name = 0xADDR;` list into the `[[section]].functions`
  TOML array N64Recomp's own symbol file format expects. Not yet run against anything real -- there's no confirmed
  full function list yet to feed it.
- The ROM (`rom/battletanx_ga_usa.z64`) and the large raw probe dumps
  (`assets/unk_*.bin`, several megabytes each, essentially fragments of the
  ROM itself) were deliberately **not** brought into this repo's tracked
  tree -- see "Heads up" below.

### Also present in this repo: a from-scratch N64Recomp-style scaffold

Before finding this uploaded work, a parallel scaffolding pass (same
session) set up `CMakeLists.txt`, `.gitmodules` (N64Recomp,
N64ModernRuntime, RecompFrontend, rt64), `patches/`, `include/`, and
`BattleTanxGASyms/` in the usual N64Recomp project layout -- the build-system side of what this project will eventually
need, once real symbols exist. That's still in the repo and still correct;
it just hasn't been exercised against anything yet, since the symbol table
it expects doesn't exist. The splat-based work above is the actual path to
producing that symbol table. See `PROGRESS.md` for that side's status.

### Heads up: the ROM ended up in this repo's history (resolved)

Two archives uploaded early on contained the ROM dump and raw excerpts of
it. That history was rewritten before the repository went public: no
branch or tag contains them, and GitHub no longer serves those commits
(checked in round 133).

## 2026-09-18 (evening, after seven rounds of real splat runs)

### Today's arc: crt0 stub -> confirmed resident code -> the overlay wall

Ran splat for real on the owner's machine (see "Blocked" below for why that
couldn't happen in the sandbox that built this scaffold). Getting it
running took a few config bugs (top-level segments must be `type: code`
with an explicit `subsegments` entry; splat resolves `base_path` relative
to the config file's own directory, not the invocation directory) -- all
fixed in `tools/splat.yaml`.

From there, seven rounds of narrowing (full history is in the comments at
the top of `tools/splat.yaml` -- worth reading in full, it's a genuinely
useful log of what worked and what didn't):

1. Scanning the whole ROM as one segment hung -- no `jr $ra` ever found.
2. Bounding it at the hang point produced a wall of raw `.word` output.
   Reading it by hand: real code is a **0x38-byte crt0 stub**
   (`0x80000400`-`0x80000438`) that clears BSS then does
   `jal 0x8009ED9C ; nop` -- strong additional confirmation the compiler is
   IDO/SN64-family, not GCC (this is the textbook idiom).
3. Probed the `jal` target (ROM `0x9F99C`) in a small window. Fully clean.
4-6. Widened progressively (8KB, then 128KB, then ~1.1MB) chasing a second
   hang, which turned out to be a misread: a `Select-String` count of 7,522
   "invalid instruction" hits at 128KB was wrongly written off as "small
   isolated data pockets" before confirming where output actually stopped.
   Checking the output directory directly (not just the progress bar) found
   it frozen writing a 0-byte file at the exact address those samples
   started at. **Confirmed real resident code: `0x9F99C`-`0xA449C` (~19KB),
   VRAM `0x8009ED9C`-`0x800A389C`.**
7. That confirmed 19KB block calls out to three further addresses
   (`func_801055CC`, `func_80105DB0`, `func_80105DD0`). Probed each
   individually rather than extending the linear scan again. All three
   turned out to be **texture/pixel-looking data**, not code, from byte
   zero -- not a partial corruption like every previous wall. This is the
   signature of an **overlay slot**: the real code the game expects at
   these RAM addresses gets DMA'd in at runtime from elsewhere in the ROM;
   what's sitting at the naive "linear" ROM offset is just whatever
   unrelated asset happens to occupy that byte range.

   (2026-09-27 note: re-examined above -- the unconditional, argument-free
   way `func_80105DB0` gets called from the very first instructions of the
   very first function the game runs doesn't fit a demand-loaded overlay
   well. Leading theory now is a wrong ROM-offset mapping past this point,
   not necessarily an overlay. Still open.)

**Where this leaves us**: this ROM has a real, non-trivial statically-
resident block (crt0 stub + ~19KB of dispatcher-style logic), which is more
than nothing, but code reachable beyond that isn't reliably at
`vram - 0x7FFFF400` in the ROM file. Further progress needs the actual
**overlay loader** -- almost certainly a DMA/file-load routine somewhere in
that confirmed 19KB block -- which is a Ghidra job (reading real code for
`osPiStartDma`-shaped calls), not something splat's config can find by
guessing more addresses.

## Done (2026-09-18 plan, out of date)

- Confirmed the supplied ROM is v64 byte-swapped despite its `.n64`
  extension; normalized to big-endian `.z64`; header matches expected USA
  identification (`NBQE`) -- see `syms/rom_info.md`.
- Scaffolded the repo: `lib/` submodules for N64Recomp, N64ModernRuntime,
  RT64, RecompFrontend; `src/`, `include/`, `syms/`, `patches/`, `tools/`
  layout.
- Documented the known USA-ROM boot-timing race as a patch to expect --
  see `patches/README.md`.
- Got real, clean disassembly confirming the crt0 stub and ~19KB of
  resident dispatcher code, and confirmed (empirically, not by assumption)
  that this game uses an overlay system for code beyond that.

## Blocked / needs to happen elsewhere (2026-09-18, out of date)

The cloud sandbox this scaffold was built in has PyPI, npm, and crates.io
blocked by egress policy (confirmed genuine 403s). splat's real dependency
chain (`spimdisasm`, `rabbitizer`) couldn't be installed there. All the
actual disassembly work above happened on the owner's machine instead, driven
interactively from this session.

(2026-09-27 note: not true in every cloud sandbox -- see above.)

## Next steps, in order (2026-09-18, out of date)

1. Ghidra pass (N64 loader plugin) over the confirmed resident block
   (`0x9F99C`-`0xA449C`). Specifically look for DMA/file-read calls
   (`osPiStartDma` or equivalent) -- that's the overlay loader, and finding
   it is what unblocks reading any code beyond the resident block.
   (2026-09-27: `tools/OverlayScan6.java` is a Ghidra script written for
   this; not yet run. Worth trying headless in a cloud sandbox before
   assuming it needs the owner's machine.)
2. Once the loader is found, figure out its table format (what maps an
   overlay ID/address to a ROM source location) -- that turns "guess a jal
   target and hope" into "look it up properly."
3. Check whether the original 1998 BattleTanx N64 ROM is available, to
   byte-match shared engine/libultra functions against it --
   still useful for identifying functions within the confirmed resident
   block, independent of the overlay question.
4. Locate the USA boot-race branch (`patches/README.md`) in the real
   symbol map and turn it into a real N64Recomp TOML patch entry.
5. Once the overlay mechanism is understood, start standing up the
   N64Recomp TOML config proper and get a first compile against
   N64ModernRuntime + RT64.
