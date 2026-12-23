# x3GPS for PengVIn (Linux native port)

Native Linux port of the Windows mod `x3GPS` 0.3.2 by Alexr03 (MIT) as a PengVIn
mod: `x3gps.so`, PengVIn mod ABI v1.6. It makes the map's GPS take a sensible
way to your waypoint (wrong-way roads, best side of the pin, shortest distance,
avoid highways), lays the game's race chevrons along the route, and sets the
minimap's zoom. No game file is opened for writing.

## Use (players)

- PengVIn **0.3.1 or newer** (native mod ABI 1.6), Arch Linux or another Linux
  x86-64 with glibc.
- GTA VI Xbox build **1.0.2.1 exactly** (same as the Windows mod).
- Package layout: `mod.toml`, `x3gps.so`, `icon.png`, `README.md`.

Quick path, if you already have a package:

1. Close the game.
2. Copy the `x3gps` package folder into PengVIn's mods folder (`title.mods` in
   `~/.config/PengVIn/config.toml`, or the **Mods** tab in `pengvin gui`).
3. Enable **x3GPS** in the Launcher's **Mods** tab and start the game.
4. Check `<mods>/.pengvin/logs/x3gps.log`. On 1.0.2.1 it begins:
   `x3GPS 0.3.2 loaded: waiting for the game` then
   `x3GPS 0.3.2: improving waypoint routes`.
   If the log says `the route start is not the expected code`, another build or
   mod is in the way and x3GPS stays idle.

To remove it: disable/remove the mod in PengVIn, then delete `<mods>/x3gps/`.
There is no `Installer.bat` or `x3gps.ini` on Linux.

### Settings and menu

Settings are PengVIn typed settings under **Pause → Settings → PengVIn → Mods**,
saved in `<mods>/.pengvin/config/x3gps.toml`; the Windows `x3gps.ini` is not
used. The rows are the same as the Windows menu:

| Key | Default | Meaning |
| --- | --- | --- |
| `ignore_one_way` | on | Allow routes against one-way streets. |
| `best_side` | on | Route to the better side of the pin. |
| `shortest_distance` | off | Plan by metres instead of time. |
| `avoid_highways` | `Bicycles, scooters` | Keep routes off highways: `Off`, `Bicycles, scooters`, `Always`. |
| `minimap_zoom` | 100 | Minimap zoom on foot, in percent of the game's own (30–300). |
| `minimap_zoom_driving` | 100 | The same while in a vehicle. |
| `arrows` | on | Lay route arrows on the road. |
| `arrows_colour` | Blue | Route, White, Yellow, Orange, Red, Pink, Purple, Blue, Green, Race pink. |
| `arrows_spacing` | 5 | Metres between arrows (3–10). |
| `arrows_distance` | 200 | How far ahead the arrows reach (50–600 m). |
| `arrows_pulse` | on | Pulse the arrows in a wave; off leaves them still. |

Four `Apply preset: …` buttons set the three routing switches to Default, Smart,
Shortest or Legal. The open-menu hotkey is a PengVIn action (`open_menu`,
`Home` by default) and can be rebound under **Hotkeys**.

The Windows mod's own panel is ported as an overlay menu, still opened with the
action key: the same 12 rows, `< Default / Smart / Shortest / Legal / Custom >`
preset row, blue-edge x3 styling and `Up/Down move    Left/Right change    <key>
close` footer. While open, it takes the arrow/enter/escape keys from the game;
other keys still reach the game as on Windows.

Not ported: the x3Console `gps` command and Mods-menu button (x3Console is a
Windows DLL; use the PengVIn settings page) and the research-only `test_pin` /
`test_kinds` switches in `x3gps.ini`.

## Build from source

Requirements: `g++` (or `clang++` with `CXX=clang++`) with C++20, bash and
coreutils. No game files are needed to build or test.

```sh
scripts/pengvin/build.sh          # -> dist/x3gps.so and dist/mod.toml
scripts/pengvin/test.sh           # unit tests against a fake PengVIn host
scripts/pengvin/package.sh        # -> dist/x3gps/{mod.toml,x3gps.so,README.md,icon.png}
```

Copy `dist/x3gps/` into PengVIn's mods folder.

Manual build:

```sh
g++ -shared -fPIC -O2 -std=c++20 -Wall -Wextra -Werror -fvisibility=hidden \
    -DX3GPS_VERSION='"0.3.2"' -I linux/include \
    -o dist/x3gps.so linux/x3gps.cpp -pthread
```

`linux/include/pengvin_mod.h` is a verbatim copy of PengVIn 0.3.1's
`crates/pengvin-mod/include/pengvin_mod.h` (commit `2aba0df`, sha256
`9be9b77241c192b2cdc000d1a1148cb75f6c11cb599849e76d465ef4db16b013`), vendored so
builds do not depend on a PengVIn checkout path.

### Package layout

```text
<mods>/x3gps/
├── mod.toml                 # name/version/library = "x3gps.so"/abi = "1.6"
├── x3gps.so
├── icon.png                 # Mods page tile
└── README.md                # shown on the Mods page (linux/PACKAGE_README.md)
```

Logging goes to PengVIn's mod log: `<mods>/.pengvin/logs/x3gps.log` (and the
run log), with the same messages as `x3gps.log` on Windows.

## How the port works

The title is the same Xbox 1.0.2.1 PE image executed natively by PengVIn, so the
same RVAs, byte checks and native handlers are used. Only the platform glue is
new:

- **Hook on `start_route` (RVA `0x2A780B0`).** `host->hooks.stage_entry` stages
  the hook at boot with the 8 expected prologue bytes
  (`56 48 83 EC 20 48 89 D6`; FNV-1a 64 `0x08a8aa05626137bb`, same as the
  Windows detour). The `before` callback gets `rcx = manager`, `rdx = request`
  in a `pengvin_regs_t` frame and does the same work as the Windows detour:
  captures the waypoint request for the tick, restores the game's own rules on
  later requests for the pin, applies the routing rules, and redirects a
  re-request for an answered pin to the helper blip. Memory goes through
  `host->memory.read/write` (fault-guarded); shared state is under a mutex.
- **Hooks on the frame function (RVA `0x00B0C990`).** Staged the same way with
  its 6 prologue bytes (`56 57 48 83 EC 28`; FNV `0x8f010f00e3b4ee83`). Runs
  `paused_tick` when no script tick has come for 500 ms, so a setting changed on
  the pause map replans the pin's route, just like the Windows mod.
- **Tick.** PengVIn calls `callbacks.tick` on the title's script thread (elected
  per frame by its script hook). No ViceHook or tick-native detours are needed:
  `small_bike`, `on_tick`, `minimap` and `arrows_tick` run in the same order and
  at the same intervals as the Windows tick, plus the once-a-minute tick-cost
  line. Before `player_ready`, the tick only records the timestamp.
- **Natives and title functions.** All native handlers keep the title's call
  context (`args`, `returns`, count/reserved) in `rcx`, so they are called with
  `host->memory.call_win64(base + rva, {&frame}, 1, ...)`. The two title
  functions that take a float (`icon number` and `icon fade`) cannot receive an
  XMM argument through `call_win64`; two tiny Win64 stubs made with
  `host->hooks.alloc_near_stub` do `movd xmm0, r8d; jmp [rip+0]; target` and
  receive `{slot, part/0, float_bits}`. `start_route`'s inner part, the natives
  lock enter/leave, and the icon create/state/remove functions are called the
  same way, all fault-guarded by `call_win64`.
- **Arrows.** Direct port of `src/arrows.inc` (geometry, layout, colours, the
  game's 128 icon slots and five icon functions) with the same checks (icon code
  signatures, colour data walk, `ours()` slot validation). The whole arrow step
  runs inside `host->memory_ext.run_guarded`; icon slots, the GPS slot and the
  icon-kind table are read/written through guarded memory calls.
- **Settings and menu.** `host->config` registers the 11 typed settings and the
  four preset buttons (persisted under `.pengvin/config/`). The overlay panel
  is drawn in `callbacks.overlay` with `pengvin_overlay_t` (`rect`, `text`,
  `measure`), scaled from the output height, and navigated in `callbacks.on_key`
  (returning `true` consumes the key); `host->actions` registers `open_menu`
  (`Home` default, rebindable, consumed) and `actions_ext.format_binding` names
  the current key in the footer. The menu closes when the title window loses
  focus.

## Tests

```sh
scripts/pengvin/test.sh
```

builds `linux/x3gps.cpp` into a test binary with `-Wall -Wextra -Werror` and
runs `linux/tests/test_x3gps.cpp`: a fake PengVIn host, fake title memory and
fake Win64 calls, no game files. 154 checks cover:

- entry refusal for bad ABI/size, callback installation, both staged hooks with
  their exact expected bytes, the two 19-byte float stubs, settings and action
  registration with defaults/ranges/choices;
- the route hook: rule bits (one-way, distance, highway kinds), preserving the
  game's own rules per pin, ignoring slot 2, and redirecting a re-request for an
  answered pin;
- the planning state machine: baseline route, hidden helper blip, trial routes
  (14 m ring, slot 2, undrawn), better-side selection and log line, re-aiming
  the waypoint route, keeping the game's route when the gain is too small, all
  16 trials, a cleared waypoint, the paused-tick replan, and the
  `player_ready` gate;
- minimap zoom on foot and driving, percentage math, restore at 100%, and
  unreadable config logging;
- arrow geometry (the same checks as `tests/arrows_test.cpp`), GPS route line
  reading, chevron `lay()`/`ours()`/`take()` with slot validation, the
  icon-number float hand-off (float bits in `r8`, part in `edx`), and the
  chevron colour walk/set/restore;
- the overlay menu rows, presets, key handling and drawing; settings-bit and
  small-bike logic.

Validation against real data (not in tests):

- Validation against the real 1.0.2.1 executable (read-only): image size
  `0xB06D000`, timestamp `0x6AF783D4`; `start_route` bytes hash
  `0x08a8aa05626137bb`; frame-function bytes hash `0x8f010f00e3b4ee83`; all five
  icon signatures; and all 26 native handler RVAs match PengVIn 0.3.1's
  `native_catalog.rs`.
- `scripts/pengvin/test.sh` is clean under ASan/UBSan as well.
- Loaded in PengVIn 0.3.1 on the real 1.0.2.1 files (45 s smoke run):
  `x3gps.log` showed `loaded: waiting for the game`, `improving waypoint routes`,
  `arrows: on, 5 m apart as far as 200 m`, and `stopped` on exit. That means
  PengVIn's boot byte check accepted both staged entry hooks, both Win64 float
  stubs were allocated, the script-thread tick ran, and the live icon-code
  signature check passed. A full drive with a waypoint (route rewrite, arrows,
  minimap zoom, menu input) was not exercised in that short run.

## Known limitations

- The mod targets one build (1.0.2.1), like the Windows DLL. On another build
  the entry hooks are refused by PengVIn's byte check and x3GPS stays idle with
  a line in the log.
- Calling the game's native handlers directly through `call_win64` (rather than
  `natives.invoke`) is what lets the paused-tick path and the fixed-RVA port work
  from the frame hook; PengVIn's own fault guard and script-lock restore wrap
  each call. If a future PengVIn build moves native handlers, the RVAs here
  would need updating with a new game build anyway.
- The x3GPS research switches (`test_pin`, `test_kinds`) and x3Console
  integration are Windows-only and not ported.
- The menu shows the version from `linux/mod.toml` at build time
  (`-DX3GPS_VERSION`), defaulting to `0.3.2`.
- In-game verification: the smoke load is described under Tests; route planning,
  arrows and the menu were not driven through a full gameplay session in PengVIn
  during this port.

## Updating to a new upstream release

Maintainer-only (rebases the port branch):

```sh
scripts/pengvin/update.sh                    # fetch tags, rebase, bump mod.toml, rebuild
scripts/pengvin/update.sh --no-build
scripts/pengvin/update.sh --tag v0.3.3 --remote origin --branch pengvin-linux
```

It refuses a dirty tree, backs up the branch as `<branch>-backup-<timestamp>`,
rebases only the port commits after the previous upstream `v*` tag onto the new
tag, updates `version` in `linux/mod.toml`, rebuilds `dist/x3gps.so`, and never
pushes or touches `main`. After an upstream release, re-check the RVAs in
`linux/x3gps.cpp` against the new build.

## License and credits

- Original Windows mod and `src/` implementation: Alexr03
  ([x3GPS](https://github.com/Alexr03/x3GPS), MIT).
- Linux/PengVIn port: George.
- Route arrows knowledge from Route Arrows by SpysyWeeb (MIT).
- `linux/include/pengvin_mod.h` is from PengVIn 0.3.1 (`pengvin-mod` crate,
  GPL-3.0-or-later). The Linux port files (`linux/`, `scripts/pengvin/`) are
  licensed GPL-3.0-or-later; see `linux/LICENSE`. The upstream Windows mod's MIT
  licensing is unchanged.
- Free fan-made mod, not affiliated with Rockstar Games, Take-Two or the brands
  shown.
