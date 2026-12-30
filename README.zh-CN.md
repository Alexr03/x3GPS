<p align="center"><img src="docs/x3gps-title.png" alt="x3GPS" width="860"></p>

<p align="center">
  <a href="https://github.com/Alexr03/x3GPS/releases/latest"><img src="https://img.shields.io/github/v/release/Alexr03/x3GPS?color=008cff&label=download" alt="最新版本"></a>
  <img src="https://img.shields.io/github/downloads/Alexr03/x3GPS/total?color=008cff" alt="总下载量">
  <img src="https://img.shields.io/badge/game%20build-1.0.2.1-008cff" alt="游戏版本 1.0.2.1">
  <img src="https://img.shields.io/badge/license-MIT-008cff" alt="MIT 许可证">
</p>

<p align="center"><a href="README.md">English</a> | <a href="README.tr.md">Türkçe</a> | <b>简体中文</b></p>

x3GPS 让地图上的 GPS 给你规划一条更合理的路线到导航点，沿路线在路面上铺好箭头，还能调整小地图缩放。
整个模组只有一个自带游戏内菜单的 DLL，不需要脚本扩展（script extender），也不用装别的组件。

<p align="center">
  <img src="docs/x3gps-menu.png" alt="菜单的 Routes（路线）标签页" width="425">
  <img src="docs/x3gps-menu-arrows.png" alt="菜单的 Arrows（箭头）标签页" width="425">
  <img src="docs/x3gps-menu-turns.png" alt="菜单的 Turns（转弯）标签页" width="425">
  <img src="docs/x3gps-menu-minimap.png" alt="菜单的 Minimap（小地图）标签页" width="425">
</p>

## 功能简介

游戏自带的 GPS 只规划合法路线，瞄准的是离导航点最近的那条车道。导航点稍微落偏到马路另一侧几米，它就可能让你绕整个街区去那边。
游戏内实测，同一条街上相距 12 m 的两个导航点，给出的路线分别是 1321 m 和 2637 m。

- **单行道逆行。** 路线可以反方向穿过单行道。
- **优选导航点一侧。** 如果离导航点几米远的位置能走上短得多的路线，路线就会改去那里，你的导航点位置不变。
- **最短距离。** 按里程规划，不按预计时间规划。
- **路面路线箭头。** 开车时，游戏自带的竞速箭头会沿你通往导航点的路线铺在路面上，不用盯着小地图也能跟着走。颜色、间距、向前延伸的距离，以及是否流动闪烁都可以调。
- **转弯悬浮箭头。** 前方每个转弯处会浮着一个更大的箭头来指路。
- **自动转向灯。** 车辆会在路线上的转弯前自己打转向灯。
- **小地图缩放。** 步行和开车各有一个缩放档位，范围是游戏默认缩放的 30%（视野最远）到 300%（视野最近）。

改完设置后，通往当前导航点的路线会立刻重新规划，开着暂停地图时改也一样。

## 效果示例

每组图里都是同一个导航点和同一辆车，红色是游戏自带的路线，青色是 x3GPS 在 Shortest（最短距离）预设下的路线。

<p align="center"><img src="docs/x3gps-example-1.png" alt="游戏让你绕街区去导航点，x3GPS 直接开过去" width="720"></p>

<p align="center"><img src="docs/x3gps-example-2.png" alt="游戏让你下高速再绕回来，x3GPS 走匝道" width="720"></p>

图里对比了小地图在游戏默认缩放和 30% 缩放下的画面，30% 时视野能延伸的距离超过默认的三倍。
游戏本身在你加速时还会把视野拉得更远一些。

<p align="center"><img src="docs/x3gps-minimap.png" alt="小地图在默认 100%、停车时 30% 和高速行驶 30% 下的画面" width="860"></p>

## 路线箭头

开车时，箭头会沿着通往导航点的路线铺在路面上，不用盯小地图也能跟着走。用的是游戏自带的竞速箭头，会贴着路面坡度，从车头前几米开始铺，开到跟前时淡出，停车十秒后也消失。

| 菜单项 | 可选值 | 默认值 |
| --- | --- | --- |
| Route arrows（路线箭头） | On（开）、Off（关） | On（开） |
| Colour（颜色） | Route（小地图路线颜色）、White（白）、Yellow（黄）、Orange（橙）、Red（红）、Pink（粉）、Purple（紫）、Blue（蓝）、Green（绿）、Race pink（游戏自带的竞速粉） | Blue（蓝） |
| Spacing（间距） | 相邻两个箭头相距 3 到 10 m | 5 m |
| Distance（距离） | 向前铺到你前方 50 到 600 m | 200 m |
| Pulse（脉冲） | On（开）是一波从你这头向前跑的流动效果，Off（关）则静止不动 | On（开） |
| On mission routes（任务路线） | On（开）、Off（关），你自己没标导航点时，箭头会沿任务路线显示 | On（开） |
| Mission colour（任务箭头颜色） | 跟上面的颜色一样 | Race pink（竞速粉） |

- 这些颜色直接取自游戏，所以会跟着游戏的色盲模式设置一起变。
- 游戏大约能提供 67 个箭头，所以间距设成 5 m 时，不管 Distance 设多大，最多都只能铺到 320 m。把间距拉大一点才能铺得更远。
- 它们对游戏性能的负担很小，一个箭头只做一次，然后就固定在那儿。`x3gps.log` 每分钟会记一次 x3GPS 每个 tick 的开销，以及其中箭头占了多少。

### 转弯

菜单 Turns（转弯）标签页里有两个开关，默认都是开着的。

- **Floating arrows（悬浮箭头）** 浮在每个转弯处的路面上方 5 m 高，最远能到前方 150 m。左转、右转会直接指方向，遇到岔路或出口需要靠左、靠右时，箭头会斜着指向那一侧。颜色跟路线箭头一致，就算关掉路面箭头也能单独开。
- **Automatic turn signals（自动转向灯）** 会在转弯、岔路、出口或掉头前 4 秒亮起，对应距离 30 到 150 m，按车速算。等红绿灯时一直亮着，转过去之后熄灭。
- 两者都跟着游戏自己的路线方向走，所以普通弯道不会被当成转弯。

## 安装

1. 从 [Releases](https://github.com/Alexr03/x3GPS/releases/latest) 下载 zip 并解压。
2. 把 `x3GPS.dll` 拖进你用的 runner（加载器）的 `mods` 文件夹，没有这个文件夹就新建一个。
   - Vodka 0.7.0 及更高版本，放在 `vodka.exe` 旁边的 `mods`。
   - larp，以及 0.7.0 之前的 Vodka，放在 `%LOCALAPPDATA%\larp\mods`。
3. 启动游戏并按 **Home**。

AmericasLauncher 可以帮你完成这些操作，入口依次是 Mods、Browse Portwatch mods、x3GPS、Review install。

**Linux** 上可以用 GegudeBR 单独维护的 PengVIn 移植版
[x3gps-pengvin](https://github.com/GegudeBR/x3gps-pengvin)，这个版本有问题请到那个仓库反馈。

更新时把新的 `x3GPS.dll` 拖到旧的上面覆盖即可，`x3gps.ini` 里的设置会保留。要卸载就删掉 `x3GPS.dll` 以及它旁边的 `x3gps.ini` 和 `x3gps.log`。

x3GPS 只支持游戏 1.0.2.1 版本。其他版本下它不会生效，会在 `x3gps.log` 里写明。

## 菜单说明

> 游戏内菜单目前只有英文，下面保留菜单里的英文原名，括号里附中文意思，方便对着屏幕看。

| 按键 | 作用 |
| --- | --- |
| Home | 打开或关闭菜单 |
| Q、E | 切换标签页，Routes、Arrows、Turns 或 Minimap |
| Up、Down | 在选项之间上下移动 |
| Left、Right、Enter | 修改当前选项 |
| Backspace、Escape | 关闭菜单 |

菜单开着的时候，这些按键不会传给游戏。选项下面那一行小字会解释当前选中的选项是干什么的。

Routes 标签页第一行 Preset（预设）可以循环切换四套路线开关组合。

| 预设 | Wrong-way roads（逆行） | Better side（优选一侧） | 规划方式 |
| --- | --- | --- | --- |
| **Default**（默认） | 关 | 关 | 按时间，完全用游戏自己的路线规划，不做改动 |
| **Smart**（智能） | 开 | 开 | 按时间 |
| **Shortest**（最短距离） | 开 | 开 | 按距离 |
| **Legal**（守法） | 关 | 开 | 按时间 |

新装的默认是 Smart。

**Avoid highways**（避开高速）在同一个标签页里，但不属于预设组合，可选 Off（从不避开）、Bicycles, scooters（骑自行车或踏板摩托时避开）、Always（总是避开）。
当你或导航点在高速上而且实在没别的路走时，路线最后还是会上高速。

Arrows（箭头）标签页见 [路线箭头](#路线箭头)，Turns（转弯）标签页见 [转弯](#转弯)。

## 设置文件

菜单会把设置保存到 DLL 旁边的 `x3gps.ini`，第一次改设置时就会生成。
仓库里也放了一份 [示例文件](config/x3gps.ini)，每个设置都带注释。
你也可以手动改，改动会在半秒内生效。

| 设置项 | 默认值 | 含义 |
| --- | --- | --- |
| `open_key` | 36 | 打开菜单的按键，填 [Windows 虚拟键码](https://learn.microsoft.com/windows/win32/inputdev/virtual-key-codes)，36 就是 Home。 |
| `ignore_one_way` | 1 | 设为 1 时允许路线逆着单行道走。 |
| `best_side` | 1 | 设为 1 时走导航点更顺路的一侧。 |
| `shortest_distance` | 0 | 1 按距离规划，0 按时间规划。 |
| `avoid_highways` | 1 | 避开高速。0 不避开，1 骑自行车或踏板摩托时避开，2 任何车都避开。 |
| `minimap_zoom` | 100 | 步行时的小地图缩放百分比，200 是拉近一倍，50 是视野远一倍。 |
| `minimap_zoom_driving` | 100 | 开车时的小地图缩放，规则同上。 |
| `arrows` | 1 | 1 在通往导航点的路面上铺箭头。 |
| `arrows_colour` | 7 | 0 Route（路线色）、1 White（白）、2 Yellow（黄）、3 Orange（橙）、4 Red（红）、5 Pink（粉）、6 Purple（紫）、7 Blue（蓝）、8 Green（绿）、9 Race pink（竞速粉）。 |
| `arrows_spacing` | 5 | 相邻箭头的间距，单位米，范围 3 到 10。 |
| `arrows_distance` | 200 | 箭头向前铺的距离，单位米，范围 50 到 600。游戏大约只给 67 个箭头，所以间距 5 m 时最多铺到 320 m。 |
| `arrows_pulse` | 1 | 1 让箭头一波波向前流动，0 保持静止。 |
| `arrows_mission` | 1 | 1 在你没标导航点时，也把箭头铺到任务路线上。 |
| `arrows_mission_colour` | 9 | 任务箭头的颜色，编号跟 `arrows_colour` 一样。 |
| `turn_signs` | 1 | 1 在前方每个转弯上方浮一个大箭头，把 `arrows` 设为 0 时也能单独生效。 |
| `turn_signals` | 1 | 1 在路线每个转弯前自动打转向灯。 |

## 注意事项

- **步行时游戏不规划路线。** 上了车以后 x3GPS 才会改路线。
- **只在你开车时生效。** 坐出租车、RydeMe 的车，或者坐在其他车辆的乘客位上时，路线都保持游戏原来的样子。
- **优选一侧的搜索要花几秒。** 游戏里原本那条路会先显示，找到更好的之后再换过去。
- **自行车和踏板摩托是靠猜的。** 自行车按游戏自己的分类认，踏板摩托则是按极速低于 30 m/s 的摩托车来猜。这两类车还没在游戏里实测过，`x3gps.log` 会记下每辆车被当成了什么。
- **箭头只在你开车时显示。** 你自己有导航点时跟着你的路线走，没导航点时跟着任务路线走。不是每个任务都有路线，比赛还是用比赛自己的箭头。原地站满十秒后箭头会淡出。前方路面还没加载出来时，箭头会先浮在路线略高一点的位置，等路面加载好再贴下去。
- **路线改动主要针对你自己标的导航点。** 由任务设定的路线还没测试过这套重规划。
- **菜单是盖在游戏窗口上的一块面板。** 只录制游戏画面时录不到它。
- **能跟脚本扩展一起用。** x3GPS 本身不需要脚本扩展。加载了 ViceHook 时（VISE 会自带一个 `ViceHook.dll`），x3GPS 用它的 tick 来跑，不去碰游戏的原生函数（natives），所以不会妨碍那些 hook 了原生函数的模组。`x3gps.log` 会写明 tick 来自哪里。
- **出问题就查日志。** DLL 旁边的 `x3gps.log` 记了每个导航点做了什么，例如 `route 1304 m instead of 2638 m, aimed 14 m from the pin`（原本 2638 m，实际走出 1304 m，选点在导航点附近 14 m 处）。

## 自己编译

需要 Visual Studio 的 C++ 工具和 CMake。

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

生成的 DLL 在 `build\Release\x3GPS.dll`。[docs/gps-notes.md](docs/gps-notes.md)（英文）讲了 x3GPS 的工作原理和目前已知的游戏 GPS 机制。

## 发布版本

在 `CMakeLists.txt` 里改版本号，在 [CHANGELOG.md](CHANGELOG.md) 里加上对应的版本段落，然后推送一个名为 `release/<version>` 的分支。
工作流会编译 DLL，发布 `x3GPS-v<version>.zip` 到 `v<version>` release，并把这一段更新日志作为发布说明。

## 许可证

MIT，见 [LICENSE](LICENSE)。游戏路面箭头的机制（图标槽位与函数、箭头颜色名称、路线点的存储位置）参考了 SpysyWeeb 的 [Route Arrows](https://github.com/SpysyWeeb/route-arrows)，同样采用 MIT 许可。
游戏存储路线方向的位置参考了 garuspl 的 [GPS HUD](https://github.com/garuspl/gta6-gps-hud)。
这里的箭头代码是 x3GPS 自己写的。顶部标题使用了 Chakra Petch 和 Barlow 字体，两者都采用 SIL Open Font License。
