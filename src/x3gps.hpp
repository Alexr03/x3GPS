// What x3gps.cpp and menu.cpp share.
#pragma once

#include <windows.h>

// The settings file, x3gps.ini beside the DLL. Both sides read it; the menu writes it.
const wchar_t* x3gps_ini();

// How the colours of the arrows look, roughly, in the order of arrows.inc's kArrowColours: 0xBBGGRR. For
// until the game has been asked: its own colours are its to change (colour-blind settings).
constexpr COLORREF kColourLooks[] = {RGB(34, 232, 205), RGB(255, 255, 255), RGB(255, 229, 0), RGB(255, 138, 0), RGB(228, 42, 32),
                                     RGB(255, 85, 164), RGB(170, 93, 212), RGB(42, 126, 252), RGB(52, 199, 89), RGB(255, 116, 166)};

// What the menu and x3Console can have done with the route: the game's side does it within a moment.
enum class Do { Nothing, Clear, Order, Nearest, Along, Drive };
void x3gps_do(Do what);

// The kinds of place it can find: menu.cpp has their names, stops.inc their pictures, in the same order.
constexpr int kPlaceKindCount = 19;

// Asked while the menu is open: the metres to the nearest place of the kind chosen, or one of these.
constexpr int kFindUnknown = -1, kFindNone = -2;
int x3gps_find_metres();
// How one of them looks in the game now, for the menu.
COLORREF x3gps_colour(int which);
// Whether the Stops tab can do what it says in this game.
enum { kStopsOn, kStopsNoClicks, kStopsOff };
int x3gps_stops();
// Whether auto drive is on, or how it last ended.
enum { kAutoOff, kAutoOn, kAutoNoCar, kAutoNoRoute, kAutoNotHere };
int x3gps_auto();

// A line in x3gps.log.
void x3gps_log(const char* line);

// Starts the in-game menu on a thread of its own.
void x3gps_menu(HINSTANCE self);
