// What x3gps.cpp and menu.cpp share.
#pragma once

#include <windows.h>

// The settings file, x3gps.ini beside the plugin. Both sides read it; the menu writes it.
const wchar_t* x3gps_ini();

// Mounts the settings page in vise-menu once that is loaded. Call from the tick.
void x3gps_menu_tick();
