<p align="center"><img src="docs/x3gps-title.png" alt="x3GPS" width="860"></p>

<p align="center">
  <a href="https://github.com/Alexr03/x3GPS/releases/latest"><img src="https://img.shields.io/github/v/release/Alexr03/x3GPS?color=008cff&label=download" alt="Latest release"></a>
  <img src="https://img.shields.io/badge/game%20build-1.0.2.1-008cff" alt="Game build 1.0.2.1">
  <img src="https://img.shields.io/badge/license-MIT-008cff" alt="MIT licence">
</p>

x3GPS makes the map's GPS take a sensible way to your waypoint, and lets you set the minimap's
zoom. It is one DLL with its own in-game menu: no script extender, nothing else to install.

<p align="center"><img src="docs/x3gps-menu.png" alt="The x3GPS menu" width="460"></p>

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
2. Drag `x3GPS.dll` and `x3gps.ini` into larp's mods folder, `%LOCALAPPDATA%\larp\mods` (make the
   folder if it is not there).
3. Start the game and press **Home**.

To update, drag the new `x3GPS.dll` over the old one; keep your `x3gps.ini`. To remove x3GPS, delete
the two files.

x3GPS is for game build 1.0.2.1. On any other build it does nothing and says so in `x3gps.log`.

## The menu

| Key | Does |
| --- | --- |
| Home | Opens and closes the menu |
| Up, Down | Move between rows |
| Left, Right, Enter | Change the row |
| Backspace, Escape | Close |

While the menu is open, these keys do not reach the game.

The first row steps through four presets of the routing switches:

| Preset | Wrong-way roads | Better side | Plans by |
| --- | --- | --- | --- |
| **Default** | off | off | time: the game's own routing, untouched |
| **Smart** | on | on | time |
| **Shortest** | on | on | distance |
| **Legal** | off | on | time |

A fresh install starts on Smart.

## Settings file

The menu saves to `x3gps.ini`, beside the DLL. You can edit it by hand too; a change takes effect
within half a second.

| Setting | Default | Meaning |
| --- | --- | --- |
| `open_key` | 36 | The key that opens the menu, a [Windows virtual-key number](https://learn.microsoft.com/windows/win32/inputdev/virtual-key-codes). 36 is Home. |
| `ignore_one_way` | 1 | 1 allows routes against one-way streets. |
| `best_side` | 1 | 1 routes to the better side of the pin. |
| `shortest_distance` | 0 | 1 plans by distance, 0 by time. |
| `minimap_zoom` | 100 | Minimap zoom on foot, in percent. 200 is twice as close, 50 shows twice as far. |
| `minimap_zoom_driving` | 100 | The same while in a vehicle. |

## Good to know

- **The game plans no route while you are on foot.** x3GPS changes routes once you are in a vehicle.
- **The better-side search takes a few seconds.** The game's own route shows first, then switches
  if a better one was found.
- **Made for your own waypoint.** Routes that missions set have not been tried with it.
- **The menu is a panel laid over the game's window.** A recording of the game alone does not show
  it.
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

Set the version in `CMakeLists.txt`, then push a branch named `release/<version>`. The workflow
builds the DLL and publishes `x3GPS-v<version>.zip` as release `v<version>`.

## Licence

MIT, see [LICENSE](LICENSE). The title above is set in Chakra Petch and Barlow, both under the SIL
Open Font License.
