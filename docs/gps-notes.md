# How x3GPS works, and what is known of the game's GPS

Notes for people changing x3GPS. Everything here is for build 1.0.2.1.

## How it works

Every route of every slot starts in one title function, `start_route(manager, request)` at RVA
`0x2A780B0`. x3GPS detours it (the bytes it replaces are checked by hash, so another build is
refused, not patched).

- **Rules.** The request carries a word of flags at `+0x18` that the search reads: bit 1 makes links
  one-way, bit 2 makes the cost metres instead of seconds. x3GPS clears or sets them in the request
  before the game sees it. This costs nothing.
- **No highways.** The dword at `+0x24` has one bit per kind of road node a route may pass; kind 0
  is the highway. x3GPS clears bit 0 when highways are to be avoided (always, or on a bicycle or a
  scooter: `IS_THIS_MODEL_A_BICYCLE`, or `IS_THIS_MODEL_A_BIKE` with
  `GET_VEHICLE_ESTIMATED_MAX_SPEED` under 30 m/s, of the player's last vehicle). A pin or a start on
  a highway then has no route (the slot is neither pending nor filled), and x3GPS plans again with
  highways. Seen in the game on 2026-12-15, in a car with "always": 7842 m with 119 highway nodes
  became 8276 m with none, and a pin on a highway fell back. The bicycle and scooter test was not
  seen: the car read 60.5 m/s.
  The game builds its later requests for a pin from the one the slot kept, rules included, so
  x3GPS remembers the rules of the first request for each pin and starts every later one from
  them. Without that, rules it had changed stayed changed after the switches were turned off.
- **Best side.** The waypoint's request names its destination as a blip. x3GPS makes a blip of its
  own (hidden: the game's `blip_modifier_hidden`, and scale 0), moves it to each trial point in turn
  and starts a route to it in slot 3, with drawing off. Slot 1 is the scripts' and slot 2 is RydeMe's
  (its fare quote and its driver's route): up to 0.3.2 the trials ran in slot 2 and took it from the
  ride. GTAVIMap found that slot's use (github.com/sizzlins/gtavimap-native, v0.6.2). Then it starts
  the waypoint's route again, aimed at that blip where the best trial was. When the game asks for
  the same pin's route again it gets the same answer; a new pin, or none, removes the blip.
- **Only at the wheel.** Ten times a second the tick compares the ped in the driver's seat
  (`GET_VEHICLE_PED_IS_IN`, `GET_PED_IN_VEHICLE_SEAT` with seat -1) with the player's. On foot or as
  a passenger the requests pass unchanged, the helper blip is removed and the pin gets the game's
  own route back; at the wheel it is planned again. With no tick x3GPS cannot tell, and changes the
  rules of every route as before. Tried in the game on 2026-12-24, with the trials in slot 3: taxi and RydeMe rides work.
- **Natives.** Called at their handlers' addresses (`n_...` in `src/x3gps.cpp`), each under a guard: a
  fault is logged, gives back the natives' lock and turns x3GPS off until the game restarts.
- **A script extender's tick.** When `ViceHook.dll` is loaded and exports `scriptRegister` and
  `scriptWait` (ViceHook's own; VISE's compat layer ships one too), x3GPS registers a script there
  and ticks from it every 16 ms, and detours no native for the tick. The exports are found by name
  at run time. The DLL appears after x3GPS: ten seconds are allowed for it, and two minutes when
  `vise_core.dll` is loaded, since VISE 0.9.0 attached its `ViceHook.dll` more than two seconds
  after the title's code was there (2026-12-19). Seen by Solilord with ViceHook 0.3.5 on x3GPS
  0.2.0 (PR #2), and on 2026-12-19 with VISE 0.9.0's `ViceHook.dll` under Vodka (routes, better side,
  zoom and arrows all ran); not yet seen across ViceHook's reload key.
  Beside VISE the own tick natives were detoured and gave no tick at all (the same was reported
  beside ViceHook). Issue #7 (Vodka 0.8.0, Leonida Exchange's VISE adapter and PandaMart v7)
  had the same symptom; the likely cause is another mod detouring a tick native after x3GPS, so
  the title calls that mod's hook and the return address x3GPS sees is in that mod. Since 0.3.2 a
  call from outside the title still ticks when a title frame is within three non-x3GPS frames up
  the stack (`through_a_hook`), and the log names the mod once. That walk does not get past
  PandaMart v7, seen 2026-12-21: it replaces the script VM's one native call site (title RVA
  `0x3DE750B`, `vzeroupper; call r15`) with a call to a stub in memory of no module and with no
  unwind data, which calls the handler from `phonemod-v7.dll`. So while that site is not the title's
  own bytes, a call from any module but x3GPS ticks (`dispatch_hooked`).
  When no own tick comes in a minute the log says how often the tick natives were called from
  outside the title, and from which module. If the script never runs, the log says so after five minutes and there is no tick:
  the own detours are not installed late, since that would bring the clash back.
- **While the game is paused.** No script runs on the pause map, so neither tick comes (seen
  2026-12-19 with ViceHook's: a setting changed on the map did not replan until the map was
  closed). The title function at RVA `0xB0C990` runs on the main thread every frame, paused or
  not: it is the one that leaves the game's update out while paused, and x3Vice's address table
  has it as `pause_safe_tick` (x3Vice redirects the call to it, x3GPS detours its first six
  bytes, so the two do not meet). When no tick has come for half a second it plans the pin's
  route again after a change of settings, with `MAP::IS_WAYPOINT_ACTIVE` and the route start only.
  That also covers a game where no script tick ever comes: it then takes the settings it starts
  from itself (before 0.3.2 it waited for a tick to set them, so it never ran).
  The better side waits for the next script tick, which plans once more in full. Seen in the
  game on 2026-12-19, beside VISE: six changes on the map each planned again, no fault.
- **The arrows and the game's drawing.** The title function at RVA `0x22B040` copies the icons in use
  (count at `0x914B5D8`, slots at `0x914B7E0`) to the list it draws (`0x9155FF0`) without taking the
  icons' lock (`0x91607F0`), which create, remove and the others all take. Remove empties a slot's
  definition before it takes the slot off the list, so a copy at that moment held a null definition,
  read at `0x39F8CC5` (issue #22). x3GPS runs the copy holding that lock. Reproduced on 2026-12-30
  outside the game, with the title's own create, remove and copy on two threads: a crash within a
  hundred copies as it is, none in 1.2 million with the lock.
- **The tick.** With no script extender loaded to give one, the tick rides on three natives the game's
  scripts call all the time (`kTickNatives`): their handlers are detoured, and a call that comes
  from the title's own code runs the tick first, at most 60 times a second. `x3gps.log` names the
  native the ticks come from. PLAYER_PED_ID is
  deliberately not one of them: PandaMart (`phonemod-v6.6.dll`) detours it too, and two detours on
  it ended in a stack overflow (`0xc00000fd`) or blocked PandaMart's. x3GPS only calls it, for the
  minimap zoom.
- **Minimap zoom.** The minimap manager (global pointer at RVA `0x74FC260`) points at the radar
  config in use at `+0x498`: a row of floats behind a name hash, the first of which is the zoom,
  larger being closer. Seen in the game on 2026-12-09: it is 7.25 on foot and in a car alike, and
  doubling it zoomed in at once. x3GPS multiplies it by the setting for on foot or driving
  (`PED::IS_PED_IN_ANY_VEHICLE`), five times a second, and puts the game's value back when the
  setting returns to 100 or the game changes config. `HUD::SET_RADAR_ZOOM_TO_DISTANCE` only hands a
  number to the HUD (manager `+0x45c`, flag bit 1 of `+0x452`) and showed no change.
- **The minimap's place and size** (`src/minimap.inc`). Read from the exe and from the running game's
  memory on 2026-12-30; moving and resizing were seen working in the game that day. The HUD's minimap is one of the game's own UI
  objects, not Scaleform. Its update is `0xB83EC0` (element), on the UI's thread. From the element up
  (`+0x70` is the parent): the group, the frame, a stack (vtable `0x631AD00`), a content box, a region of the
  screen (vtable `0x6312440`), the screen. The region holds nothing but this.
  - In an object: margins `+0x30` left, `+0x3C` bottom; `+0x60` and `+0x64` its side of the parent (0 left or top, 2 right or
    bottom); `+0xA0` the room it was given, `+0xB0` its size, `+0x108` its scale, `+0x120` its place
    on the screen, `+0x14C` what changed, `+0x16C` how many children. Units are 2160 to the
    screen's height: the map is 604 x 336 at 64 from the left and 56 from the bottom.
  - Place is worked out by `0x591260`. An object's scale multiplies its own margins too, from the top left.
  - Only a region draws scaled: `0x76C1B0` (vtable `+0x150`), run after a region is laid out, copies its
    child's scale to the region's `+0x1C0`, which the drawing (`0x593C00`) uses. A scale set on the stack moves
    the layout, and the picture stays its size and goes astray. The layout (`0x12A4FB0`) writes the child's scale
    anew each time, so x3GPS sets its own in a detour on `0x76C1B0`. Vtable `+0xA8` has an object
    and all in it placed again.
  - Checked by running the title's own layout and drawing code on a copy of the game's memory, outside the
    game, with x3GPS's code and hooks: ten settings, also after a new layout, all to the unit, and the defaults leave the
    game's exact values.
  - The map is drawn to a picture of its own that the HUD stretches, so a big minimap may look soft.
- **North up.** The manager's `+0x450` (16 bits) is the heading the map is locked at, -360 for none. x3GPS
  writes 0 only over -360, and puts back only its own. Not confirmed on the screen yet.

No route is planned while the player is on foot (the game's own behaviour), so the trials wait until
the player is in a vehicle. The game's own route is shown while they run. They stop early: at the
first trial that is a quarter shorter than the game's route, or after the near ring of eight if that
found a gain. All sixteen take 4 to 10 seconds.

**The better way, not built:** the search runs backwards from one end node (`0x531C4A0`; the call to
`0x5D8060` ahead of its loop looks like the seeding, read only). Seeding it from every road node within some 30 m of the pin would make one search pick
the best side, with no blip, no trials and no wait. That is a change inside the search and needs
runs of the game to get right.

Seen in the game on 2026-12-08, twelve pins from one parked car: `ignore_one_way` alone shortened one
route (2638 m to 1655 m), `shortest_distance` alone five, both together all twelve (by 2 to 20 %).
With the defaults, `best_side` then re-aimed two of the twelve (2463 m to 1870 m, 2638 m to 2287 m)
and kept the game's route for the rest.

### Stops, the police and the solid line

Adapted from GPS-Tools by Broekmans (vendor/gps-tools). Each part checks the title's code first and stays off, with a line in the log, when it is not the code it was written for.

- `route.inc` lets the title's junction search (RVA 0x531C4A0) finish, then, for the player's waypoint alone and only when there are stops or areas, runs GPS-Tools' search over the same graph and writes its answer over the title's labels. The title makes the points, the line and the directions from it as always. Whose request it is comes from the task's hand-over (0x2948150). Two cuts the title makes in a finished route, which would drop stops, are left out for these routes (0x29481C8, 0x2948AC8), and a route of more than 2559 points is thinned (0x1435C69).
- `stops.inc` detours the map's update (0x2325160) for clicks and keeps the pins. The end is always the player's own waypoint. A change bumps `g_route_version`; the tick, or `paused_tick` on the pause map, plans again when the version planned is older. The better-side trials are left out when the route is x3GPS's own.
- `heat.inc` reads the wanted areas once a second, under the title's lock.
- `drive.inc` lifts the auto drive's camera by the title's own native, and always gives it back.
- `line.inc` shows the line as markers (0x39FF910), which the title forgets after each frame. Scripts do not run in every frame (17 to 30 times a second in Vodka Continued), so the tick only prepares the line; it is shown from a detour where the title closes its list of markers (0xB16980), once a frame on one of its worker threads.

## What is known of the GPS (build 1.0.2.1)

Read from the title's code and checked in the game on 2026-12-08, except where it says "read only".

**The request** (`0x58` bytes): `+0` slot (i8), `+1`, `+2` two bytes that are 1 for a drawn route,
`+4` two floats (15, 20) and `+0xc` one (1200), `+0x10` a style hash, `+0x14` flags, `+0x18` the
rules word, then three 65-bit masks of road-node flags (a qword and a dword each) at `+0x1c`, `+0x28`
and `+0x34`, `+0x48` a pointer to the destination object, `+0x50` a u32. A blip destination is
`0x18` bytes: class pointer, kind 4 at `+8`, the blip's handle at `+0x10`. `start_route` frees the
destination when it is done; its inner part at `0x2A780E0` does not, and that is what the plugin
calls for its own routes.

**The masks.** Flipping every bit of the request in turn (432 routes) showed six that change the
route, all in the masks: the first mask says which nodes a route may pass (one bit cleared: no
route), the second which node it may start at (one bit cleared: the route started 400 m away), the
third which it may end at. No bit of the flags or of the rules word changed that test route.
Each mask is a qword of node flags and a dword of node kinds, one bit per kind (the node's byte at
`+0x2b`, which `PATH::_GET_VEHICLE_NODE_TYPE` returns): along routes out of the city, kind 0 had a
speed limit of 30 m/s (highway), kind 1 26.8 (one node) and kind 2 17 to 18 (streets). In the first
mask's kinds (`+0x24`), clearing bit 0 takes the route off the highway and clearing bit 2 leaves no
route. The word at `+0x14` is not a kind mask: clearing all of it changed nothing.

**The slots.** A slot is `0x2fb90` bytes; `manager + 0x30` points at the array. The route's point
count is at `+0x10`, its points (16 bytes each) from `+0xa0`, its length at `+0x2fa78`, and the
request is kept from `+0x2f990`. Slot 0 is the player's destination. `PATH::_GET_VALUE_OF_GPS_SETTING`
has two settings, 0 and 1; neither chooses the route (setting 1 = 1 leaves no route at all).

**The directions.** A slot also holds the game's own directions for its route: their count is the dword
at `+0x84` (room for `+0x80`), a pointer to them at `+0x88`. Each is four dwords: the route point where
it begins, how many points it covers, its kind (0 straight on, 2 turn, 3 keep, 4 and 5 other turns, 6
U-turn, 7 arrive) and its side (1 right, 2 left, 0 none). The place of the list, the kinds and the sides
are from GPS HUD by garuspl (github.com/garuspl/gta6-gps-hud), who saw them in the game. The first two
numbers are read from the title's code at `0x2A7BCE6`, which drops the points driven past: it takes
their number off the first, and once that is 0 off the second, and removes the direction when the
second runs out. The list alone is a poor guide to turns (issue 20): it names some where the route runs
all but straight and leaves some out. So x3GPS's signs and turn signals come from the shape of the route
(`find_turns` in `src/arrows.inc`), and the list only lowers how much of a bend is a turn: 25 degrees
near a direction, 50 elsewhere. The degrees are chosen by reasoning, not yet tried on the game's routes.

**The spoken directions** go by the same turns (`src/talk.inc`: what to say and when; `src/voice.cpp`:
playing it). The clips are whole sentences made with Kokoro by `scripts/make-voices.py`, 54 a voice,
IMA ADPCM in `assets/*.voice`, and resources in the DLL, since the release is the DLL alone. Windows'
wave output plays them on a thread of its own; nothing in the game's sound is touched. A turn is told
by its place, so the route planned anew does not call it twice. Nothing is queued: while a line plays,
the next waits and is then chosen for where the car is. The arrival is said 35 m before the route's end,
or when the waypoint goes with less than 80 m left; how near the game lets the car come before it
takes the waypoint away has not been measured. A turn is called once, eight seconds before it (200 to
400 yards), and only with words that end two seconds before it; else it has its chime alone. Until
2026-12-30 a call was repeated nearer, which at speed ran 400, 300 and 200 yards together.

**The turn signals** are `VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(vehicle, left, on)`, seen working in the
game on 2026-12-27. Read only: it does
nothing for a vehicle that is gone (the handle is resolved and checked), and setting an indicator that
is on already changes nothing (`0x6C4F0`), so x3GPS asks again twice a second.

**The search** (read only, by an agent; `%TEMP%` held the dumps). An A* over nodes of `0x3c` bytes
and links of `0x14`, run backwards from the end node, at `0x531C4A0`; `0x531CA20` expands one link
and `0x531D860` filters nodes. The cost is time by default: link length x 150 / speed, plus 1125
(7.5 s) for a turn. U-turns are refused outright. The start node is scored by the vehicle's heading
as well as distance; the end node only by distance, which is the flaw `best_side` works round.

## Research tools

Two settings in `x3gps.ini` are for tests driven from outside the game: `test_pin = X Y` puts the
waypoint there (once per change of the line), and `test_kinds = 1` logs the kinds of road node
along each route with their mean speed limit.

`research/spike.luau` is the VISE script the measurements were made with (it needs VISE; x3GPS itself does
not): one action per run, named at its top. Its `bits` and `routes` actions worked with a research
build that flipped one bit of the request per route on command; that build is not kept, the script
says how it worked.
