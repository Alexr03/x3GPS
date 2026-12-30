# Changelog

What is new, changed and fixed in each release of x3GPS. The release workflow publishes a
version's section here as that release's notes, so add the section before pushing the release
branch.

## Unreleased

### Added

- **Several stops on one route.** Click the map again to add a stop, up to eight; hold the mouse button to
  put it where it makes the least detour; click a stop to take it off. The new Stops tab can sort them into
  the shortest order, clear the route, and make clicks add stops only with T held, or not at all.
- **Routes round the police.** Round red wanted areas, and the circle the police search in while you
  are out of sight, unless that is far longer. *Avoid the police* in the Routes tab, on to start with.
- **Find the nearest.** Gun store, gas station, garage and sixteen more: go to the nearest, or
  add the one with the least detour to your route. Only places the game shows on your map are found.
- **Auto drive with the normal camera.** The game's own auto drive, without its cinematic view.
- **A solid line instead of arrows.** *Look* in the Arrows tab: Arrows or Line.
- The stops, finder and auto drive are x3Console commands too: `gps clear`, `gps order`, `gps nearest food`,
  `gps along gas`, `gps drive`.

  All of these are built on GPS-Tools by Broekmans (MIT). Thank you!
- **Spoken directions.** A voice calls the turns while you drive: "In two hundred yards, turn left",
  earlier the faster you are and only when there is time for the words, two turns close together in one
  breath, a chime at the corner itself, and a word at the start, on arrival and when you drive the wrong
  way. Three voices, each with lines of its own: **Calm**, **Dry** and **Vice**. In the menu's Turns tab,
  with the volume and a switch for the chime; choosing a voice says a line in it.
- **Arrows that stand out less, or more.** A new Style tab: opacity, size, far arrows that fade, and arrows
  all along the route, fewer on straights or only near turns. Subtle, Normal and Bold set them together, as
  does `gps style subtle` in x3Console. The ideas are GoatCamelORilla's (#19). Thank you!
- **Move and resize the minimap.** *Move right* and *Move up* in the Minimap tab put it anywhere on the
  screen, and *Size* makes it half to twice as big. What the game shows with the map goes along.
- **Keep north up.** The minimap stays still and your arrow turns, unless a mission sets the map itself.

### Fixed

- **Floating arrows and turn signals only at real turns.** They took every left and right in the
  game's own directions, even where the route runs all but straight, and missed turns the game gives
  no direction for. They now go by how much the route bends. The floating arrow hangs over the middle
  of the turn, not where its direction begins (#20).
- **A rare crash while driving with the arrows on.** The game could draw an arrow at the very moment
  x3GPS removed it, and crash. Found and traced by lucas-martinati (#22).

## 0.4.0

### Added

- **Floating arrows over turns.** A bigger arrow floats over each turn ahead on your route, up to
  150 m away, pointing left or right; at a fork or an exit it points half up to the side to keep to.
  They are in the route arrows' colour, and can be on with the arrows on the road off (#17).
- **Automatic turn signals.** Your vehicle signals by itself before a turn, a fork, an exit or a
  U-turn on the route, four seconds ahead (30 to 150 m), and stops once you are through it.

  Both follow the game's own directions for the route, a mission's included when *On mission
  routes* is on. Where the game keeps those directions was learnt from GPS HUD by garuspl.

### Changed

- **A new menu.** The options are in four tabs, Routes, Arrows, Turns and Minimap, which **Q** and **E**
  change. Presets and highways show every choice at once, numbers have a slider, colours show the
  colour, and a line at the bottom says what the chosen option does. Options that do nothing
  because the arrows are off are greyed out. Your settings and `x3gps.ini` stay as they are.

### Fixed

- **The native versions of larp-more-better 0.9 and Tequila 0.7.** They run a converted, larger copy
  of the game, which x3GPS did not recognise, so it did nothing. It now knows the game by its code.
  **This has not been tried on either one yet**: if you use one, please say in #18 whether it works.
  Thanks to @igorfradi, who found this and fixed it first in their fork.

## 0.3.3

### Added

- **Arrows on mission routes.** When a mission shows a route on the minimap and you have no waypoint
  of your own, the arrows lie along the mission's route, in a colour of their own (Race pink to start
  with). The route itself stays the game's. Two new menu rows: on or off, and the colour. Which slot
  a mission's route is in was learnt from Route Arrows by SpysyWeeb. Thanks to @AJarland (#16).

### Fixed

- **Taxi and RydeMe rides.** x3GPS changed the waypoint's route whoever was driving, so during a
  ride it allowed wrong-way roads, planned trial routes and re-aimed the route at a blip of its
  own. It now leaves the route to the game while you are on foot or a passenger, and plans it
  again when you take the wheel. The route arrows show only when you drive.
- **RydeMe stuck on "Confirm Destination".** The better-side search used GPS slot 2, which RydeMe
  uses for its fare and its driver's route. It now uses slot 3. Thanks to GTAVIMap by sizzlins,
  which found this, and to @AJarland for both ride fixes (#10, #16).

## 0.3.2

### Added

- **x3Console.** With [x3Console](https://github.com/Alexr03/x3Console) installed, `gps` in the
  console lists x3GPS's settings, `gps <setting> <value>` sets one and `gps preset smart` picks a
  preset and `gps menu` opens or closes x3GPS's menu; the console's Mods menu has an "Open the menu" button for x3GPS. Without x3Console
  nothing changes.

### Fixed

- **No tick beside PandaMart v7.** PandaMart hooks the place where the game's scripts call every
  native, so the calls x3GPS ticks from reached it from PandaMart's code, and x3GPS took them for
  PandaMart's own calls and ignored them: no better side, minimap zoom or arrows, and a change of
  settings did nothing. It now ticks through such a hook (that one, or another mod's hook on the
  tick natives themselves), and `x3gps.log` names the mod once. Thanks to @VVYRSCH (#7).
- **Settings changes with no tick.** When no tick came at all, changing a setting did not plan the
  route again. The pause-map fallback now does that whenever there is no tick, paused or not.

### Changed

- `x3gps.log` gets its first line as soon as x3GPS loads, and says when it is waiting for
  ViceHook.dll. Before, nothing was written until that wait was over, up to two minutes with VISE
  loaded, so x3GPS did not show in x3Console until then.
- `x3gps.log` says after one minute, not five, when no tick has come and where the game's natives
  were called from instead.

## 0.3.1

### Changed

- **Ticks from ViceHook when it is loaded.** With `ViceHook.dll` in the game (ViceHook's own, or
  the one VISE brings) x3GPS runs on its script thread and no longer detours natives for its
  tick, which is where it got in the way of other mods. Without one it ticks as before.
  `x3gps.log` says which. x3GPS still needs no script extender. Thanks to @Solilord (#2).
- `x3gps.log` says so when x3GPS's own tick has not come within five minutes, and where the
  game's natives were being called from instead.

### Fixed

- **No better side, minimap zoom or arrows beside VISE or ViceHook.** With a script extender in
  the game x3GPS's own tick never came, so only the routing rules worked. It now ticks from the
  extender, as above.
- **Settings changed on the pause map.** The route to your pin is now planned again at once,
  where before it changed only when the map was closed. The better-side search still waits until
  the game runs again.

## 0.3.0

### New

- **Route arrows on the road.** While you drive, the game's own race chevrons lie along the route
  to your waypoint, on the road and following its slope, so you can follow the route without
  watching the minimap. They fade as you reach them and after ten seconds standing still.
- Five new menu rows for them: on or off, colour (ten, Blue to start with), spacing (3 to 10 m),
  distance (50 to 600 m) and pulse. With the pulse off the arrows lie still.

### Fixed

- **Clashes with other mods that hook `PLAYER_PED_ID`.** x3GPS no longer detours that native.
  With PandaMart loaded, one mod blocked the other or the game crashed with a stack overflow;
  the same detour is what made the rotating-quicksave mod refuse to start. Thanks to
  @zenaura-eng (#5).

### Changed

- **Less work on the game's thread.** Settings are kept in memory and `x3gps.ini` is read again
  only after it was written. Before, the file was opened and parsed about twenty times a second.
  A change in the menu or by hand still takes effect within half a second.
- `x3gps.log` now says once a minute what x3GPS costs each tick, and how much of that is the
  arrows.

### Good to know

- The arrows follow your own waypoint's route only, not a mission's or a race's.
- **Vodka 0.7.0 and later** reads mods from the `mods` folder beside `vodka.exe`, not from
  `%LOCALAPPDATA%\larp\mods`. If x3GPS stopped loading after a Vodka update, move `x3GPS.dll` and
  `x3gps.ini` there.
- How the game's chevrons work was learnt from [Route Arrows](https://github.com/SpysyWeeb/route-arrows)
  by SpysyWeeb (MIT). x3GPS's arrows are its own code and need no script hook.
