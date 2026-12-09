# How x3GPS works, and what is known of the game's GPS

Notes for people changing x3GPS. Everything here is for build 1.0.2.1.

## How it works

Every route of every slot starts in one title function, `start_route(manager, request)` at RVA
`0x2A780B0`. x3GPS detours it (the bytes it replaces are checked by hash, so another build is
refused, not patched).

- **Rules.** The request carries a word of flags at `+0x18` that the search reads: bit 1 makes links
  one-way, bit 2 makes the cost metres instead of seconds. x3GPS clears or sets them in the request
  before the game sees it. This costs nothing.
  The game builds its later requests for a pin from the one the slot kept, rules included, so
  x3GPS remembers the rules of the first request for each pin and starts every later one from
  them. Without that, rules it had changed stayed changed after the switches were turned off.
- **Best side.** The waypoint's request names its destination as a blip. x3GPS makes a blip of its
  own (hidden: the game's `blip_modifier_hidden`, and scale 0), moves it to each trial point in turn
  and starts a route to it in slot 2, which the game leaves unused, with drawing off. Then it starts
  the waypoint's route again, aimed at that blip where the best trial was. When the game asks for
  the same pin's route again it gets the same answer; a new pin, or none, removes the blip.
- **Natives.** Called at their handlers' addresses (`n_...` in `x3gps.cpp`), each under a guard: a
  fault is logged, gives back the natives' lock and turns x3GPS off until the game restarts.
- **The tick.** With no script extender to give one, the tick rides on four natives the game's
  scripts call all the time (`kTickNatives`): their handlers are detoured, and a call that comes
  from the title's own code runs the tick first, at most 60 times a second. `x3gps.log` names the
  native the ticks come from. In the game the ticks came
  from `PLAYER::PLAYER_PED_ID` and `MISC::GET_GAME_TIMER`.
- **Minimap zoom.** The minimap manager (global pointer at RVA `0x74FC260`) points at the radar
  config in use at `+0x498`: a row of floats behind a name hash, the first of which is the zoom,
  larger being closer. Seen in the game on 2026-12-09: it is 7.25 on foot and in a car alike, and
  doubling it zoomed in at once. x3GPS multiplies it by the setting for on foot or driving
  (`PED::IS_PED_IN_ANY_VEHICLE`), five times a second, and puts the game's value back when the
  setting returns to 100 or the game changes config. `HUD::SET_RADAR_ZOOM_TO_DISTANCE` only hands a
  number to the HUD (manager `+0x45c`, flag bit 1 of `+0x452`) and showed no change.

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

**The slots.** A slot is `0x2fb90` bytes; `manager + 0x30` points at the array. The route's point
count is at `+0x10`, its points (16 bytes each) from `+0xa0`, its length at `+0x2fa78`, and the
request is kept from `+0x2f990`. Slot 0 is the player's destination. `PATH::_GET_VALUE_OF_GPS_SETTING`
has two settings, 0 and 1; neither chooses the route (setting 1 = 1 leaves no route at all).

**The search** (read only, by an agent; `%TEMP%` held the dumps). An A* over nodes of `0x3c` bytes
and links of `0x14`, run backwards from the end node, at `0x531C4A0`; `0x531CA20` expands one link
and `0x531D860` filters nodes. The cost is time by default: link length x 150 / speed, plus 1125
(7.5 s) for a turn. U-turns are refused outright. The start node is scored by the vehicle's heading
as well as distance; the end node only by distance, which is the flaw `best_side` works round.

## Research tools

`spike.luau` is the VISE script the measurements were made with (it needs VISE; x3GPS itself does
not): one action per run, named at its top. Its `bits` and `routes` actions worked with a research
build that flipped one bit of the request per route on command; that build is not kept, the script
says how it worked.
