<p align="center"><img src="docs/x3gps-title.png" alt="x3GPS" width="860"></p>

<p align="center">
  <a href="https://github.com/Alexr03/x3GPS/releases/latest"><img src="https://img.shields.io/github/v/release/Alexr03/x3GPS?color=008cff&label=download" alt="Latest release"></a>
  <img src="https://img.shields.io/badge/game%20build-1.0.2.1-008cff" alt="Game build 1.0.2.1">
  <img src="https://img.shields.io/badge/license-MIT-008cff" alt="MIT licence">
</p>

x3GPS makes the map's GPS take a sensible way to your waypoint, and lets you set the minimap's
zoom. It is one [VISE](https://github.com/letilav0/VISE) plugin (`.asi`) with a settings page in VISE's menu. VISE is the
only other thing to install.

## What it does

The game's GPS only plans legal routes, and it aims at the road lane nearest your pin. Drop a pin a
few metres to the wrong side of a street and it sends you round the block to arrive on that side.
Measured in the game: two pins 12 m apart on the same street gave routes of 1321 m and 2637 m.

- **Allow wrong-way roads.** The route may go against one-way streets.
- **Route to the better side of the pin.** If a spot a few metres from your pin can be reached by a
  much shorter route, the route goes there. Your pin stays where you put it.
- **Shortest distance, not quickest.** Plans by metres, not by time.
- **Minimap zoom.** One zoom on foot and one while driving, from 30% (far) to 300% (close) of the
  game's own.

Change a setting and the route to your current pin is planned again at once.

## Examples

The same pin and the same car in each picture: the game's own route in red, x3GPS on the Shortest
preset in cyan.

<p align="center"><img src="docs/x3gps-example-1.png" alt="The game routes round the block to reach the pin; x3GPS goes straight to it" width="720"></p>

<p align="center"><img src="docs/x3gps-example-2.png" alt="The game routes down the motorway and back; x3GPS takes the slip road" width="720"></p>

The minimap at the game's own zoom and at 30%, which shows more than three times as far. The game
pulls back further still as you pick up speed.

<p align="center"><img src="docs/x3gps-minimap.png" alt="The minimap at 100%, at 30% while stopped, and at 30% while driving at speed" width="860"></p>

## Install

1. Download the zip from [Releases](https://github.com/Alexr03/x3GPS/releases/latest) and unzip it.
2. Drag `x3GPS.asi` into VISE's `plugins` folder, next to the other `.asi` files. Updates to
   America's Launcher mods do not touch it there.
3. Start the game and open VISE's menu.

To update, drag the new `x3GPS.asi` over the old one; your settings in `x3gps.ini` stay. To remove
x3GPS, delete `x3GPS.asi`, and `x3gps.ini` and `x3gps.log` beside it.

Not using VISE? [v0.2.0](https://github.com/zenaura-eng/x3GPS-redone/releases/tag/v0.2.0) is the last version that
runs as a DLL in larp's mods folder. Use only one of the two, never both.

x3GPS is for game build 1.0.2.1. On any other build it does nothing and says so in `x3gps.log`.

## The menu

Open VISE's menu, then Extensions & Custom Menus, x3GPS. It needs `vise-menu.asi` (it comes with
VISE). The page has a preset row, the three routing switches, Avoid highways, and the two minimap
zooms.

The preset row sets the three switches at once (it shows Custom when they match none):

| Preset | Wrong-way roads | Better side | Plans by |
| --- | --- | --- | --- |
| **Default** | off | off | time: the game's own routing, untouched |
| **Smart** | on | on | time |
| **Shortest** | on | on | distance |
| **Legal** | off | on | time |

**Avoid highways** is a row of its own: Off, Bicycles and scooters, or Always. When the pin or you
are on a highway and there is no other way, the route uses the highway after all.

## Settings file

The menu saves to `x3gps.ini`, beside the `.asi` (it makes the file when you first change a setting;
[the one in the repository](x3gps.ini) has every setting with a note). You can edit it by hand too; a change takes effect
within half a second.

| Setting | Default | Meaning |
| --- | --- | --- |
| `ignore_one_way` | 1 | 1 allows routes against one-way streets. |
| `best_side` | 1 | 1 routes to the better side of the pin. |
| `shortest_distance` | 0 | 1 plans by distance, 0 by time. |
| `avoid_highways` | 1 | Keeps routes off highways: 0 never, 1 on a bicycle or a scooter, 2 in every vehicle. |
| `minimap_zoom` | 100 | Minimap zoom on foot, in percent. 200 is twice as close, 50 shows twice as far. |
| `minimap_zoom_driving` | 100 | The same while in a vehicle. |

## Good to know

- **The game plans no route while you are on foot.** x3GPS changes routes once you are in a vehicle.
- **The better-side search takes a few seconds.** The game's own route shows first, then switches
  if a better one was found.
- **Bicycles and scooters are told apart by a guess.** A bicycle is what the game calls one; a
  scooter is a motorbike with a top speed under 30 m/s. Neither has been tried in the game yet:
  `x3gps.log` says what each vehicle was taken for.
- **Made for your own waypoint.** Routes that missions set have not been tried with it.
- **Something wrong?** `x3gps.log`, beside the `.asi`, says what x3GPS did for each waypoint, for
  example `route 1304 m instead of 2638 m, aimed 14 m from the pin`.

## Build it yourself

You need Visual Studio's C++ tools and CMake.

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

The plugin is `build\Release\x3GPS.asi`. [docs/gps-notes.md](docs/gps-notes.md) explains how x3GPS
works and what is known of the game's GPS.

## Releases

Set the version in `CMakeLists.txt`, then push a branch named `release/<version>`. The workflow
builds the plugin and publishes `x3GPS-v<version>.zip` as release `v<version>`.

## Licence

MIT, see [LICENSE](LICENSE). The title above is set in Chakra Petch and Barlow, both under the SIL
Open Font License.
