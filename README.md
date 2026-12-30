<p align="center"><img src="docs/x3gps-title.png" alt="x3GPS" width="860"></p>

<p align="center">
  <a href="https://github.com/Alexr03/x3GPS/releases/latest"><img src="https://img.shields.io/github/v/release/Alexr03/x3GPS?color=008cff&label=download" alt="Latest release"></a>
  <img src="https://img.shields.io/github/downloads/Alexr03/x3GPS/total?color=008cff" alt="Total downloads">
  <img src="https://img.shields.io/badge/game%20build-1.0.2.1-008cff" alt="Game build 1.0.2.1">
  <img src="https://img.shields.io/badge/license-MIT-008cff" alt="MIT licence">
</p>

<p align="center"><b>English</b> | <a href="README.tr.md">Türkçe</a></p>

x3GPS makes the map's GPS take a sensible way to your waypoint, lays arrows on the road along
the route, and lets you set the minimap's zoom. It is one DLL with its own in-game menu: no script extender, nothing else to install.

<p align="center">
  <img src="docs/x3gps-menu.png" alt="The menu's Routes tab" width="425">
  <img src="docs/x3gps-menu-stops.png" alt="The menu's Stops tab" width="425">
  <img src="docs/x3gps-menu-arrows.png" alt="The menu's Arrows tab" width="425">
  <img src="docs/x3gps-menu-style.png" alt="The menu's Style tab" width="425">
  <img src="docs/x3gps-menu-turns.png" alt="The menu's Turns tab" width="425">
  <img src="docs/x3gps-menu-minimap.png" alt="The menu's Minimap tab" width="425">
</p>

## What it does

The game's GPS only plans legal routes, and it aims at the road lane nearest your pin. Drop a pin a
few metres to the wrong side of a street and it sends you round the block to arrive on that side.
Measured in the game: two pins 12 m apart on the same street gave routes of 1321 m and 2637 m.

- **Wrong-way roads.** The route may go against one-way streets.
- **Better side of the pin.** If a spot a few metres from your pin can be reached by a
  much shorter route, the route goes there. Your pin stays where you put it.
- **Shortest distance.** Plans by metres, not by time.
- **Several stops.** Click the map again to add a stop, up to eight before the end of the route.
- **Round the police.** Routes go round red wanted areas and the circle the police search in.
- **Find the nearest.** Gun store, gas station, garage and sixteen more kinds of place, near you or on the way.
- **Auto drive with the normal camera.** The game drives your route, without its cinematic view.
- **Route arrows on the road.** While you drive, the game's own race chevrons lie along the route
  to your waypoint, so you can follow it without watching the minimap. Pick their colour, how far
  apart they are and how far ahead they reach, and whether they pulse or lie still. Or choose one solid line instead.
- **Floating arrows over turns.** A bigger arrow floats over each turn ahead and points the way.
- **Automatic turn signals.** Your vehicle signals by itself before a turn on the route.
- **Spoken directions.** A voice calls the turns, in one of three characters.
- **Minimap zoom.** One zoom on foot and one while driving, from 30% (far) to 300% (close) of the
  game's own.
- **Minimap place and size.** Move the minimap anywhere on the screen, make it half to twice its size, and
  keep north up if you like.

Change a setting and the route to your current pin is planned again at once, on the pause map too.

## Examples

The same pin and the same car in each picture: the game's own route in red, x3GPS on the Shortest
preset in cyan.

<p align="center"><img src="docs/x3gps-example-1.png" alt="The game routes round the block to reach the pin; x3GPS goes straight to it" width="720"></p>

<p align="center"><img src="docs/x3gps-example-2.png" alt="The game routes down the motorway and back; x3GPS takes the slip road" width="720"></p>

The minimap at the game's own zoom and at 30%, which shows more than three times as far. The game
pulls back further still as you pick up speed.

<p align="center"><img src="docs/x3gps-minimap.png" alt="The minimap at 100%, at 30% while stopped, and at 30% while driving at speed" width="860"></p>

## Stops

With a waypoint set, a click on the map adds a place to the route: the last one clicked is the end, the
others are stops on the way, each with a pin in a colour of its own.

| On the map | Does |
| --- | --- |
| Click a place | Makes it the new end of the route; the old end becomes a stop |
| Hold the mouse button on a place | Adds it where it makes the least detour |
| Click a stop | Takes it off the route |
| Click the end | Takes it off; the last stop is the end then |

The menu's Stops tab has the rest. **Clicks add stops** can also be Off, or With T held: then a plain
click starts a new route, as in the game. **Shortest order** sorts the stops. **Clear the route** takes
everything away. **Place to find** chooses a kind of place, and says how far the nearest is;
**Go to the nearest** makes it your next stop, and **Add one on the way** picks the one with the least
detour. Only places the game shows on your map are found.

- A stop is passed when you come within about 40 m. Reach a later one first and it is done too.
- Routes past stops are x3GPS's own; without stops or police in the way the game's are used as before.
- During missions, and while another script has a route, routes are left to the game.

**Avoid the police** (Routes tab) goes round the areas the game shows red, and round the search circle while
you are wanted and out of sight, unless that is far longer. It plans again as they come and go.

**Auto drive** (Routes tab) is the game's own, with the normal camera. Steer, use the handbrake or hold
the brake to take over.

## Route arrows

While you drive, arrows lie on the road along the route to your waypoint, so you can follow it
without watching the minimap. They are the game's own race chevrons: they follow the road's slope,
begin a few metres ahead of the car, fade as you reach them, and go after ten seconds standing
still.

| Menu row | Choices | Starts at |
| --- | --- | --- |
| Route on the road | On, Off | On |
| Look | Arrows, or one solid line. Spacing, distance and pulse are for the arrows only | Arrows |
| Colour | Route (the minimap line's colour), White, Yellow, Orange, Red, Pink, Purple, Blue, Green, Race pink (the game's own) | Blue |
| Spacing | 3 to 10 m from one arrow to the next | 5 m |
| Distance | 50 to 600 m ahead of you | 200 m |
| Pulse | On: a wave that runs away from you. Off: the arrows lie still | On |
| On mission routes | On, Off: arrows along a mission's route when you have no waypoint | On |
| Mission colour | The same colours | Race pink |

The **Style** tab makes them stand out less, or more:

| Menu row | Choices | Starts at |
| --- | --- | --- |
| Arrow style | Subtle, Normal, Bold: sets the four rows below together | Normal |
| Opacity | 10 to 100%. The floating arrows and the line follow it too | 100% |
| Size | 50 to 200% | 100% |
| Far arrows fade | On: the further ahead an arrow is, the fainter | Off |
| Arrows show | All of the route, fewer on its straights, or only near turns | All |

Subtle is 50% opacity, 80% size, far arrows faded and fewer on straights. Bold is 140% size.

- The colours are the game's own, so they follow its colour-blind settings.
- The game has about 67 arrows to give, so 5 m apart they reach 320 m however far the distance is
  set. Space them wider to reach further.
- They cost the game little: an arrow is made once and then lies where it is. `x3gps.log` says once
  a minute what x3GPS costs each tick, and how much of that is the arrows.

### Turns

In the menu's Turns tab, all on to start with:

- **Floating arrows** hang 5 m over the middle of each turn, up to 150 m ahead. They point left or
  right, or half up to one side where you keep left or right at a fork or an exit. They take the
  arrows' colour, and can be on with the arrows on the road off.
- **Turn signals** come on four seconds before a turn, a fork, an exit or a U-turn (30 to 150 m,
  by your speed), stay on while you wait at the lights, and go off once you are through.
- Both go by how much the route bends, and by the game's own directions for it: a gentle bend is
  not a turn, nor is a fork you drive straight through. A very tight bend counts as one.

### Spoken directions

A voice calls the same turns, each of them once: 200 yards ahead ("In two hundred yards, turn left"),
or up to 400 when you drive fast, and two turns close together in one breath. A chime sounds as you
reach the corner. When you are too fast for the words to be out in time it says shorter ones, or leaves
it to the chime. It also speaks at the start, on arrival and when you drive the wrong way for a few
seconds.

| Voice | Sounds like |
| --- | --- |
| **Calm** | "In two hundred yards, turn left." A polite British woman. The one it starts with. |
| **Dry** | "Left in two hundred yards." A deadpan British man. |
| **Vice** | "Two hundred yards, hang a left!" An upbeat American radio host. |

Choose one, or Off, in the menu's Turns tab: it says a line as you choose it. The volume and the
chime are below it. On a mission's route (with *On mission routes* on) it calls the turns only.
The voice plays through Windows, not the game, so the game's own volume sliders do not change it.

## Install

1. Download the zip from [Releases](https://github.com/Alexr03/x3GPS/releases/latest) and unzip it.
2. Drag `x3GPS.dll` into your runner's mods folder (make the folder if it is not there):
   - Vodka 0.7.0 and later: `mods` beside `vodka.exe`.
   - larp, and Vodka before 0.7.0: `%LOCALAPPDATA%\larp\mods`.
3. Start the game and press **Home**.

AmericasLauncher can do this for you: Mods, Browse Portwatch mods, x3GPS, Review install.

**Linux:** GegudeBR maintains a separate port for PengVIn,
[x3gps-pengvin](https://github.com/GegudeBR/x3gps-pengvin). Please report problems with it there.

To update, drag the new `x3GPS.dll` over the old one; your settings in `x3gps.ini` stay. To remove
x3GPS, delete `x3GPS.dll`, and `x3gps.ini` and `x3gps.log` beside it.

x3GPS is for game build 1.0.2.1. On any other build it does nothing and says so in `x3gps.log`.

## The menu

| Key | Does |
| --- | --- |
| Home | Opens and closes the menu |
| Q, E | Change the tab: Routes, Stops, Arrows, Style, Turns or Minimap |
| Up, Down | Move between rows |
| Left, Right, Enter | Change the row. Where it says Enter: do it |
| Backspace, Escape | Close |

While the menu is open, these keys do not reach the game. The line under the rows says what the
chosen one does.

The Routes tab's first row steps through four presets of the routing switches:

| Preset | Wrong-way roads | Better side | Plans by |
| --- | --- | --- | --- |
| **Default** | off | off | time: the game's own routing, untouched |
| **Smart** | on | on | time |
| **Shortest** | on | on | distance |
| **Legal** | off | on | time |

A fresh install starts on Smart.

**Avoid highways**, on the same tab, is not part of a preset: Off, Bicycles and scooters, or Always. When the pin or you
are on a highway and there is no other way, the route uses the highway after all.

See [Stops](#stops) for the Stops tab, [Route arrows](#route-arrows) for the Arrows and Style tabs, and
[Turns](#turns) for the Turns tab.

## Settings file

The menu saves to `x3gps.ini`, beside the DLL (it makes the file when you first change a setting;
[the one in the repository](config/x3gps.ini) has every setting with a note). You can edit it by hand too; a change takes effect
within half a second.

| Setting | Default | Meaning |
| --- | --- | --- |
| `open_key` | 36 | The key that opens the menu, a [Windows virtual-key number](https://learn.microsoft.com/windows/win32/inputdev/virtual-key-codes). 36 is Home. |
| `ignore_one_way` | 1 | 1 allows routes against one-way streets. |
| `best_side` | 1 | 1 routes to the better side of the pin. |
| `shortest_distance` | 0 | 1 plans by distance, 0 by time. |
| `avoid_highways` | 1 | Keeps routes off highways: 0 never, 1 on a bicycle or a scooter, 2 in every vehicle. |
| `avoid_police` | 1 | 1 goes round red wanted areas and the police's search circle. |
| `stops` | 1 | Clicks on the map add stops: 0 off, 1 every click, 2 with T held. |
| `find_kind` | 0 | The kind of place to find, in the menu's order. |
| `minimap_zoom` | 100 | Minimap zoom on foot, in percent. 200 is twice as close, 50 shows twice as far. |
| `minimap_zoom_driving` | 100 | The same while in a vehicle. |
| `minimap_across` | 0 | Moves the minimap right: 0 is the game's own place, 100 the right edge of the screen. |
| `minimap_up` | 0 | Moves it up: 0 is the game's own place, 100 the top of the screen. |
| `minimap_size` | 100 | Its size in percent of the game's own, 50 to 200. |
| `minimap_north` | 0 | 1 keeps north up; your arrow turns instead of the map. |
| `arrows` | 1 | 1 lays arrows on the road along the route to your waypoint. |
| `arrows_look` | 0 | 0 arrows, 1 a solid line. |
| `arrows_colour` | 7 | 0 Route, 1 White, 2 Yellow, 3 Orange, 4 Red, 5 Pink, 6 Purple, 7 Blue, 8 Green, 9 Race pink. |
| `arrows_spacing` | 5 | Metres from one arrow to the next, 3 to 10. |
| `arrows_distance` | 200 | How far ahead the arrows reach, 50 to 600 m. The game has about 67 arrows to give, so 5 m apart they reach 320 m. |
| `arrows_pulse` | 1 | 1 pulses the arrows in a wave that runs away from you; 0 leaves them still. |
| `arrows_opacity` | 100 | How strong the arrows and the line are, 10 to 100%. |
| `arrows_size` | 100 | How big the arrows on the road are, 50 to 200%. |
| `arrows_far_fade` | 0 | 1 makes arrows fainter the further ahead they are. |
| `arrows_show` | 0 | 0 arrows all along the route, 1 fewer on straights, 2 only near turns. |
| `arrows_mission` | 1 | 1 lays them along a mission's route too, when you have no waypoint. |
| `arrows_mission_colour` | 9 | Their colour there, by the same numbers. |
| `turn_signs` | 1 | 1 floats a bigger arrow over each turn ahead. Works with `arrows` at 0 too. |
| `turn_signals` | 1 | 1 works your vehicle's turn signals before each turn of the route. |
| `voice` | 1 | The spoken directions: 0 off, 1 Calm, 2 Dry, 3 Vice. |
| `voice_volume` | 20 | How loud they are, 0 to 100. |
| `voice_chime` | 1 | 1 sounds a chime as you reach a turn. |

## Good to know

- **The game plans no route while you are on foot.** x3GPS changes routes once you are in a vehicle.
- **Only while you drive.** In a taxi, a RydeMe car or any other passenger seat the route is the
  game's own.
- **The better-side search takes a few seconds.** The game's own route shows first, then switches
  if a better one was found.
- **Bicycles and scooters are told apart by a guess.** A bicycle is what the game calls one; a
  scooter is a motorbike with a top speed under 30 m/s. Neither has been tried in the game yet:
  `x3gps.log` says what each vehicle was taken for.
- **The arrows show only while you drive.** They follow your own waypoint's route, or a mission's when
  you have no waypoint; not every mission plans a route, and races keep their own arrows. They fade out when you
  have stood still for ten seconds. Where the road ahead has not loaded yet they lie a little
  above the route until it has.
- **Made for your own waypoint.** Routes that missions set have not been tried with it.
- **The menu is a panel laid over the game's window.** A recording of the game alone does not show
  it.
- **Works beside a script extender.** x3GPS needs none. When ViceHook is loaded (VISE brings a
  `ViceHook.dll` of its own) x3GPS takes its tick from it and leaves the game's natives alone, so
  it stays out of the way of mods that hook them. `x3gps.log` says where the ticks come from.
- **With [GPS-Tools](https://github.com/Broekmans/GPS-Tools)** loaded as well, only one of the two can plan
  routes past stops. If it was there first, x3GPS leaves its own stops and police avoidance off and says so in the log.
- **Something wrong?** `x3gps.log`, beside the DLL, says what x3GPS did for each waypoint, for
  example `route 1304 m instead of 2638 m, aimed 14 m from the pin`.

## Build it yourself

You need Visual Studio's C++ tools and CMake.

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

The DLL is `build\Release\x3GPS.dll`. [docs/gps-notes.md](docs/gps-notes.md) explains how x3GPS
works and what is known of the game's GPS.

## Releases

Set the version in `CMakeLists.txt`, add its section to [CHANGELOG.md](CHANGELOG.md), then push a
branch named `release/<version>`. The workflow builds the DLL and publishes
`x3GPS-v<version>.zip` as release `v<version>`, with that section as the release's notes.

## Licence

MIT, see [LICENSE](LICENSE). How the game's road chevrons work (its icon slots and functions, the
chevron's colour names, where the route's points are) was learnt from
[Route Arrows](https://github.com/SpysyWeeb/route-arrows) by SpysyWeeb, also MIT; where
the game keeps its directions for a route was learnt from
[GPS HUD](https://github.com/garuspl/gta6-gps-hud) by garuspl. The arrows' code
here is x3GPS's own.

Stops, going round the police, the finder, auto drive with the normal camera and the solid line are
built on [GPS-Tools](https://github.com/Broekmans/GPS-Tools) by Broekmans (MIT,
[its licence](vendor/gps-tools/LICENSE)): its route search is used as it is, the rest is adapted from it.
 The voices were
made with [Kokoro](https://huggingface.co/hexgrad/Kokoro-82M) (Apache 2.0), by
[scripts/make-voices.py](scripts/make-voices.py). The title above is set in Chakra Petch and Barlow, both under the SIL
Open Font License.
