// What x3gps.cpp and menu.cpp share.
#pragma once

#include <windows.h>

// The settings file, x3gps.ini beside the DLL. Both sides read it; the menu writes it.
const wchar_t* x3gps_ini();

// A line in x3gps.log.
void x3gps_log(const char* line);

// Starts the in-game menu on a thread of its own.
void x3gps_menu(HINSTANCE self);
