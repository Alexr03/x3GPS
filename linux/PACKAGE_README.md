# x3GPS — PengVIn (Linux) version

Makes the map's GPS take a sensible way to your waypoint, lays route arrows on the
road, and lets you set the minimap's zoom, for the Xbox build **1.0.2.1** of
GTA VI. Native Linux (PengVIn) port of the [Windows mod by Alexr03](https://github.com/Alexr03/x3GPS).
No game file is modified: the changes are applied in memory.

## Install

1. Close the game.
2. Copy this `x3gps` folder into PengVIn's mods folder (`title.mods`, or the
   **Mods** tab in `pengvin gui`).
3. Enable **x3GPS** in the Launcher's **Mods** tab and start the game.
4. The menu opens with **Home** (rebind it under **Pause → Settings → PengVIn →
   Mods → Hotkeys**); settings live under the same **PengVIn → Mods** page and
   are saved in `<mods>/.pengvin/config/x3gps.toml`.

## What it does

- **Allow wrong-way roads**, **route to the better side of the pin**, **shortest
  distance** and **avoid highways** (never / bikes and scooters / always).
- **Presets**: Default, Smart (a fresh install), Shortest, Legal.
- **Route arrows on the road**: on/off, colour, spacing, distance and pulse.
- **Minimap zoom** on foot and while driving, 30% to 300% of the game's own.

Change a setting and the route to the current pin is planned again within half a
second, on the pause map too.

## Controls

| Key | Does |
| --- | --- |
| Home | Opens and closes the menu (rebindable) |
| Up, Down | Move between rows |
| Left, Right, Enter | Change the row |
| Backspace, Escape | Close |

A recording of the game alone does not show the menu panel.

## Limits

- Needs **PengVIn 0.3.1 or newer** (mod ABI 1.6) and game build **1.0.2.1**
  (Xbox). On another build x3GPS logs that it does nothing.
- The game plans no route while you are on foot; x3GPS changes routes once you
  are in a vehicle.
- Made for your own waypoint; routes set by missions have not been tried.
- Another GPS/route mod may conflict; the log names refused hooks.
- Log: `<mods>/.pengvin/logs/x3gps.log`.

Credits: original x3GPS by Alexr03 (MIT); Linux/PengVIn port by Gegude
(GPL-3.0-or-later, see `linux/LICENSE` in the repository). The route-arrows
knowledge is from Route Arrows by SpysyWeeb (MIT). Free fan-made mod, not
affiliated with Rockstar Games or Take-Two.
