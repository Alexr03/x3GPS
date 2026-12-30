// x3GPS's menu: a small panel drawn over the game's window, opened with a key (Home unless
// x3gps.ini says otherwise) and driven by the keyboard. Its options are the lines of kRows, in tabs.
//
// shortcut: the panel is a borderless always-on-top window laid over the game's, not something drawn
// into the game's own frames, so a capture of the game alone does not show it. Draw it in the swap
// chain's Present if it has to be in recordings.
#include "voice.hpp"
#include "x3gps.hpp"
#include "x3console.h" // x3Console's commands and buttons; does nothing when it is not installed

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <iterator>
#include <string>

#include <objidl.h> // gdiplus.h needs it
#include <gdiplus.h>

namespace {

constexpr COLORREF kBack = RGB(8, 10, 14), kAccent = RGB(0, 140, 255), kText = RGB(235, 240, 248), kDim = RGB(130, 142, 160);
constexpr COLORREF kChosen = RGB(12, 36, 62), kTrack = RGB(44, 52, 66), kIdle = RGB(92, 102, 118); // the row chosen, a control's empty part, a row that does nothing now
// At a 1080-line game window. The panel is as tall as its fullest tab, so it does not jump between tabs.
constexpr int kWidth = 500, kHeader = 44, kTabBar = 38, kRowHeight = 40, kHelp = 58, kFooter = 32, kLeft = 20, kRight = 16;

const wchar_t* const kToggles[] = {L"ignore_one_way", L"best_side", L"shortest_distance"};
const int kToggleDefaults[] = {1, 1, 0};

// A preset is several settings at once: the three switches in kToggles' order, or the arrows' style in kStyled's.
struct Preset {
    const wchar_t* name;
    int values[4];
};
constexpr Preset kPresets[] = {
    {L"Default", {0, 0, 0}}, // the game's own routes
    {L"Smart", {1, 1, 0}},
    {L"Shortest", {1, 1, 1}},
    {L"Legal", {0, 1, 0}},
};
constexpr int kPresetCount = static_cast<int>(std::size(kPresets));
const wchar_t* const kPresetNames[] = {kPresets[0].name, kPresets[1].name, kPresets[2].name, kPresets[3].name};
const wchar_t* const kStyled[] = {L"arrows_opacity", L"arrows_size", L"arrows_far_fade", L"arrows_show"};
const int kStyledDefaults[] = {100, 100, 0, 0};
constexpr Preset kStyles[] = {
    {L"Subtle", {50, 80, 1, 1}},
    {L"Normal", {100, 100, 0, 0}},
    {L"Bold", {100, 140, 0, 0}},
};
constexpr int kStyleCount = static_cast<int>(std::size(kStyles));
const wchar_t* const kStyleNames[] = {kStyles[0].name, kStyles[1].name, kStyles[2].name};
struct PresetSet {
    const wchar_t* word; // for the console
    const Preset* list;
    int count;
    const wchar_t* const* names;
    const wchar_t* const* settings;
    const int* defaults;
    int parts;
    bool switches; // any value but 0 is on
};
const PresetSet kRoutePresets{L"preset", kPresets, kPresetCount, kPresetNames, kToggles, kToggleDefaults, 3, true};
const PresetSet kStylePresets{L"style", kStyles, kStyleCount, kStyleNames, kStyled, kStyledDefaults, 4, false};
const wchar_t* const kShows[] = {L"All", L"Fewer", L"Near turns"};
const wchar_t* const kHighways[] = {L"Off", L"Bicycles, scooters", L"Always"};
// The arrows' colours, in the order of arrows.inc's kArrowColours; kColourLooks is how each looks.
const wchar_t* const kArrowColours[] = {L"Route", L"White", L"Yellow", L"Orange", L"Red", L"Pink", L"Purple", L"Blue", L"Green", L"Race pink"};
const wchar_t* const kLooks[] = {L"Arrows", L"Line"};
const wchar_t* const kClicks[] = {L"Off", L"Every click", L"With T held"};
const wchar_t* const kPlaceNames[] = {L"Gun store", L"Gas station", L"Garage", L"Car workshop", L"Pay 'n' Spray", L"Car wash", L"Food",
                                      L"Convenience store", L"Liquor store", L"Bar", L"Clothes and shoes", L"Hairdresser", L"Tattoo parlor",
                                      L"Pawn shop", L"Jewelry store", L"Electronics", L"Shooting range", L"Home", L"Hotel or motel"};
static_assert(std::size(kPlaceNames) == kPlaceKindCount);
const wchar_t* const kVoiceNames[] = {L"Off", L"Calm", L"Dry", L"Vice"};
static_assert(std::size(kVoiceNames) == kVoices + 1);
constexpr int kArrowColourCount = static_cast<int>(std::size(kArrowColours));
static_assert(std::size(kColourLooks) == std::size(kArrowColours));

const wchar_t* const kTabs[] = {L"Routes", L"Stops", L"Arrows", L"Style", L"Turns", L"Minimap"};
constexpr int kTabCount = static_cast<int>(std::size(kTabs));

// The menu's options: a new one is a line here, and x3Console's "gps" command has it too. With
// `choices` the value is one of those names, without and `most` 1 it is a switch, else a number.
struct Row {
    int tab;
    const wchar_t* label;
    const wchar_t* help;    // at most two lines under the rows
    const wchar_t* setting; // its name in x3gps.ini; null is the preset, or an action
    int otherwise, least, most, step;
    const wchar_t* const* choices;
    const wchar_t* unit;
    const wchar_t* needs; // the switch, on when not set, without which this one does nothing
    Do act = Do::Nothing;      // not a setting: what Enter has done, and `unit` its name for the console
    bool arrows_only = false;  // does nothing for the line
};
constexpr Row kRows[] = {
    {0, L"Preset", L"Sets the three switches below together. Default leaves routes to the game.", nullptr, 1, 0, kPresetCount - 1, 1, kPresetNames, nullptr, nullptr},
    {0, L"Wrong-way roads", L"Routes may go against one-way streets.", L"ignore_one_way", 1, 0, 1, 1, nullptr, nullptr, nullptr},
    {0, L"Better side of the pin", L"Goes to a spot a few metres from your pin when the way there is much shorter.", L"best_side", 1, 0, 1, 1, nullptr, nullptr, nullptr},
    {0, L"Shortest distance", L"Plans by metres. Off plans by time, as the game does.", L"shortest_distance", 0, 0, 1, 1, nullptr, nullptr, nullptr},
    {0, L"Avoid highways", L"Keeps routes off highways, unless there is no other way.", L"avoid_highways", 1, 0, 2, 1, kHighways, nullptr, nullptr},
    {0, L"Avoid the police", L"Routes go round red wanted areas and the circle the police search in.", L"avoid_police", 1, 0, 1, 1, nullptr, nullptr, nullptr},
    {0, L"Auto drive", nullptr, nullptr, 0, 0, 0, 1, nullptr, L"drive", nullptr, Do::Drive},
    {1, L"Clicks add stops", L"A click on the map adds a stop, a click on a stop removes it. Hold the mouse button to put a stop where it fits best.", L"stops", 1, 0, 2, 1, kClicks, nullptr, nullptr},
    {1, L"Shortest order", L"Puts your stops in the order that makes the shortest drive.", nullptr, 0, 0, 0, 1, nullptr, L"order", nullptr, Do::Order},
    {1, L"Clear the route", L"Takes away your waypoint and all stops.", nullptr, 0, 0, 0, 1, nullptr, L"clear", nullptr, Do::Clear},
    {1, L"Place to find", nullptr, L"find_kind", 0, 0, kPlaceKindCount - 1, 1, kPlaceNames, nullptr, nullptr},
    {1, L"Go to the nearest", L"The nearest one becomes your next stop.", nullptr, 0, 0, 0, 1, nullptr, L"nearest", nullptr, Do::Nearest},
    {1, L"Add one on the way", L"The one that costs the least detour becomes a stop on your route.", nullptr, 0, 0, 0, 1, nullptr, L"along", nullptr, Do::Along},
    {2, L"Route on the road", L"Shows your route on the road ahead, while you drive.", L"arrows", 1, 0, 1, 1, nullptr, nullptr, nullptr},
    {2, L"Look", L"Separate arrows, or one solid line on the road.", L"arrows_look", 0, 0, 1, 1, kLooks, nullptr, L"arrows"},
    {2, L"Colour", L"Their colour. Route is the colour of the minimap's line.", L"arrows_colour", 7, 0, kArrowColourCount - 1, 1, kArrowColours, nullptr, nullptr},
    {2, L"Spacing", L"From one arrow to the next. Wider spacing lets them reach further.", L"arrows_spacing", 5, 3, 10, 1, nullptr, L" m", L"arrows", Do::Nothing, true},
    {2, L"Distance", L"How far ahead the arrows reach. At 5 m spacing the game has enough for 320 m.", L"arrows_distance", 200, 50, 600, 50, nullptr, L" m", L"arrows", Do::Nothing, true},
    {2, L"Pulse", L"A wave runs along the arrows, away from you. Off keeps them still.", L"arrows_pulse", 1, 0, 1, 1, nullptr, nullptr, L"arrows", Do::Nothing, true},
    {2, L"On mission routes", L"Shows a mission's route too, when you have no waypoint of your own.", L"arrows_mission", 1, 0, 1, 1, nullptr, nullptr, nullptr},
    {2, L"Mission colour", L"The colour on a mission's route.", L"arrows_mission_colour", 9, 0, kArrowColourCount - 1, 1, kArrowColours, nullptr, nullptr},
    {3, L"Arrow style", L"Sets the four options below together.", nullptr, 1, 0, kStyleCount - 1, 1, kStyleNames, nullptr, nullptr},
    {3, L"Opacity", L"Lower lets the road show through. For the floating arrows and the line too.", L"arrows_opacity", 100, 10, 100, 10, nullptr, L"%", nullptr},
    {3, L"Size", L"How big the arrows on the road are.", L"arrows_size", 100, 50, 200, 10, nullptr, L"%", L"arrows", Do::Nothing, true},
    {3, L"Far arrows fade", L"The further ahead an arrow is, the fainter.", L"arrows_far_fade", 0, 0, 1, 1, nullptr, nullptr, L"arrows", Do::Nothing, true},
    {3, L"Arrows show", L"All of the route, fewer on its straights, or only near turns.", L"arrows_show", 0, 0, 2, 1, kShows, nullptr, L"arrows", Do::Nothing, true},
    {4, L"Floating arrows", L"Arrows in the air over the turns ahead.", L"turn_signs", 1, 0, 1, 1, nullptr, nullptr, nullptr},
    {4, L"Automatic turn signals", L"Your vehicle signals by itself before a turn on the route.", L"turn_signals", 1, 0, 1, 1, nullptr, nullptr, nullptr},
    {4, L"Spoken directions", L"A voice calls the turns while you drive. Each says a line as you choose it.", L"voice", 1, 0, kVoices, 1, kVoiceNames, nullptr, nullptr},
    {4, L"Voice volume", L"How loud the voice and its chime are.", L"voice_volume", 20, 0, 100, 10, nullptr, L"%", L"voice"},
    {4, L"Corner chime", L"Two notes as you reach a turn that was called.", L"voice_chime", 1, 0, 1, 1, nullptr, nullptr, L"voice"},
    {5, L"Zoom on foot", L"100% is the game's own. Higher is closer, lower shows more of the map.", L"minimap_zoom", 100, 30, 300, 10, nullptr, L"%", nullptr},
    {5, L"Zoom while driving", L"100% is the game's own. Higher is closer, lower shows more of the map.", L"minimap_zoom_driving", 100, 30, 300, 10, nullptr, L"%", nullptr},
    {5, L"Move right", L"0% is the game's own place, 100% is the right edge of the screen.", L"minimap_across", 0, 0, 100, 5, nullptr, L"%", nullptr},
    {5, L"Move up", L"0% is the game's own place, 100% is the top of the screen.", L"minimap_up", 0, 0, 100, 5, nullptr, L"%", nullptr},
    {5, L"Size", L"100% is the game's own.", L"minimap_size", 100, 50, 200, 5, nullptr, L"%", nullptr},
    {5, L"Keep north up", L"The map stays still and your arrow turns.", L"minimap_north", 0, 0, 1, 1, nullptr, nullptr, nullptr},
};

constexpr int rows_in(int tab)
{
    int count = 0;
    for (const Row& row : kRows)
        count += row.tab == tab;
    return count;
}
constexpr int most_rows()
{
    int most = 0;
    for (int t = 0; t < kTabCount; ++t)
        most = max(most, rows_in(t));
    return most;
}
constexpr int kHeight = kHeader + kTabBar + most_rows() * kRowHeight + kHelp + kFooter;

HWND g_panel = nullptr;
bool g_open = false;
int g_tab = 0, g_row = 0; // the row counts within the tab
UINT g_open_key = VK_HOME;

int get(const wchar_t* name, int otherwise) { return static_cast<int>(GetPrivateProfileIntW(L"x3gps", name, otherwise, x3gps_ini())); }
void set(const wchar_t* name, int value)
{
    wchar_t text[16];
    std::swprintf(text, std::size(text), L"%d", value);
    WritePrivateProfileStringW(L"x3gps", name, text, x3gps_ini());
}

// Which preset the settings are, or -1.
int preset(const PresetSet& of = kRoutePresets)
{
    for (int p = 0; p < of.count; ++p) {
        bool same = true;
        for (int i = 0; i < of.parts; ++i) {
            const int is = get(of.settings[i], of.defaults[i]), wanted = of.list[p].values[i];
            same = same && (of.switches ? (is != 0) == (wanted != 0) : is == wanted);
        }
        if (same)
            return p;
    }
    return -1;
}

// The nth row of a tab.
const Row& row_at(int tab, int n)
{
    for (const Row& row : kRows)
        if (row.tab == tab && n-- == 0)
            return row;
    return kRows[0];
}

// What an option does, in the words under the rows.
void describe(const Row& row, wchar_t* out, std::size_t size)
{
    const bool stops = row.tab == 1, clicks = row.choices == kClicks;
    if (stops && (x3gps_stops() == kStopsOff || (clicks && x3gps_stops() == kStopsNoClicks))) {
        std::swprintf(out, size, L"Does not work here: something else has changed this part of the game. x3gps.log says what.");
    } else if (row.act == Do::Drive) {
        const wchar_t* const kSaid[] = {L"The game drives your route, with the normal camera. Steer or hold the brake to take over.",
                                        L"On. Steer or hold the brake to take over.", L"Get in the driver's seat first.", L"Set a waypoint first.",
                                        L"The game does not drive this vehicle, or not from here."};
        std::swprintf(out, size, L"%ls", kSaid[x3gps_auto()]);
    } else if (row.choices == kPlaceNames) {
        const int metres = x3gps_find_metres();
        if (metres == kFindNone)
            std::swprintf(out, size, L"You have not discovered one yet. Only places on your map are found.");
        else if (metres < 0)
            std::swprintf(out, size, L"What the two options below look for, among the places on your map.");
        else if (metres < 1000)
            std::swprintf(out, size, L"The nearest one is %d m away in a straight line.", metres);
        else
            std::swprintf(out, size, L"The nearest one is %.1f km away in a straight line.", metres / 1000.0);
    } else {
        std::swprintf(out, size, L"%ls", row.help);
    }
}

bool is_preset(const Row& row) { return !row.setting && row.act == Do::Nothing; }
const PresetSet& presets_of(const Row& row) { return row.choices == kStyleNames ? kStylePresets : kRoutePresets; }
bool is_switch(const Row& row) { return !row.choices && row.most == 1; }

// The row's value; the preset's is -1 when the switches match none.
int value_of(const Row& row)
{
    if (row.act != Do::Nothing)
        return 0;
    if (!row.setting)
        return preset(presets_of(row));
    const int value = get(row.setting, row.otherwise);
    if (is_switch(row))
        return value != 0;
    return row.choices && (value < row.least || value > row.most) ? row.otherwise : value;
}

void choose_preset(int p, const PresetSet& of = kRoutePresets)
{
    for (int i = 0; i < of.parts; ++i)
        set(of.settings[i], of.list[p].values[i]);
}

// What a change to the voice, its volume or its chime sounds like, at once. Never a direction, which could
// be taken for a real one; and the volume and the chime cut nothing off that is being said.
void hear(const Row& row)
{
    const int voice = get(L"voice", 1), volume = get(L"voice_volume", 20);
    if (!row.setting || std::wcsncmp(row.setting, L"voice", 5))
        return;
    if (!std::wcscmp(row.setting, L"voice"))
        voice_say(voice, volume, kClipStart); // voice 0 says nothing, and cuts off the one before
    else if (voice && value_of(row) && !voice_busy())
        voice_say(voice, volume, kClipChime);
}

// Left (-1), right or Enter (1). Names and switches go round at the ends, numbers stop there.
void change(const Row& row, int by)
{
    const int now = value_of(row), count = row.most + 1;
    if (row.act != Do::Nothing)
        return; // Enter alone
    if (!row.setting) {
        choose_preset(now < 0 ? 0 : (now + by + count) % count, presets_of(row));
    } else if (row.choices || is_switch(row)) {
        set(row.setting, (now + by + count) % count);
    } else { // to the next multiple of the step, from wherever x3gps.ini or the console put it
        const int to = (by < 0 ? (now + row.step - 1) / row.step - 1 : now / row.step + 1) * row.step;
        set(row.setting, min(max(to, row.least), row.most));
    }
}

// The game's window: the largest visible top-level one of this process.
HWND game_window()
{
    struct Found {
        HWND window;
        long long area;
    } found{};
    EnumWindows(
        [](HWND window, LPARAM out) -> BOOL {
            DWORD process = 0;
            GetWindowThreadProcessId(window, &process);
            RECT r;
            if (process != GetCurrentProcessId() || window == g_panel || !IsWindowVisible(window) || !GetClientRect(window, &r))
                return TRUE;
            auto& best = *reinterpret_cast<Found*>(out);
            if (const long long area = static_cast<long long>(r.right) * r.bottom; area > best.area)
                best = {window, area};
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&found));
    return found.window;
}

bool game_in_front()
{
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

// Sizes follow the game window's height. Returns the scale in 1/1000.
int place()
{
    RECT client{};
    POINT corner{};
    const HWND game = game_window();
    if (!game || !GetClientRect(game, &client) || !ClientToScreen(game, &corner))
        return 1000;
    const int scale = max(600, MulDiv(client.bottom, 1000, 1080));
    SetWindowPos(g_panel, HWND_TOPMOST, corner.x + MulDiv(48, scale, 1000), corner.y + MulDiv(180, scale, 1000), MulDiv(kWidth, scale, 1000),
                 MulDiv(kHeight, scale, 1000), SWP_NOACTIVATE | SWP_SHOWWINDOW);
    return scale;
}

void show(bool open)
{
    g_open = open;
    if (open) {
        place();
        SetTimer(g_panel, 1, 250, nullptr);
        InvalidateRect(g_panel, nullptr, FALSE);
    } else {
        KillTimer(g_panel, 1);
        ShowWindow(g_panel, SW_HIDE);
    }
}

void key_name(UINT key, wchar_t* out, int size)
{
    LONG scan = static_cast<LONG>(MapVirtualKeyW(key, MAPVK_VK_TO_VSC)) << 16;
    if (key >= VK_PRIOR && key <= VK_DELETE)
        scan |= 1 << 24; // the navigation keys are "extended": without this Home reads as "Num 7"
    if (!GetKeyNameTextW(scan, out, size))
        std::swprintf(out, size, L"key %u", key);
}

Gdiplus::Color solid(COLORREF c) { return {GetRValue(c), GetGValue(c), GetBValue(c)}; }

// Draws the whole panel, `all` being its size.
void draw(HDC dc, const RECT& all)
{
    const int scale = MulDiv(all.right, 1000, kWidth);
    auto px = [scale](int v) { return MulDiv(v, scale, 1000); };
    auto font = [&](int size, int weight, bool italic) {
        return CreateFontW(-px(size), 0, 0, 0, weight, italic, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    };
    const HFONT title = font(22, FW_BOLD, true), body = font(17, FW_SEMIBOLD, false), small_font = font(15, FW_SEMIBOLD, false);
    const HGDIOBJ old_font = SelectObject(dc, body);
    SetBkMode(dc, TRANSPARENT);

    auto fill = [&](int left, int top, int right, int bottom, COLORREF colour) {
        const RECT r{left, top, right, bottom};
        SetDCBrushColor(dc, colour);
        FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    };
    // A box leaning as x3's title does, its edges smoothed, which plain GDI cannot.
    auto slant = [&](int left, int top, int right, int bottom, COLORREF colour) {
        const int lean = (bottom - top) / 3;
        const Gdiplus::Point corners[] = {{left + lean, top}, {right, top}, {right - lean, bottom}, {left, bottom}};
        Gdiplus::Graphics on(dc);
        on.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        const Gdiplus::SolidBrush brush(solid(colour));
        on.FillPolygon(&brush, corners, 4);
    };
    auto width = [&](const wchar_t* words) {
        SIZE size{};
        GetTextExtentPoint32W(dc, words, static_cast<int>(std::wcslen(words)), &size);
        return static_cast<int>(size.cx);
    };
    auto text = [&](const wchar_t* words, int left, int top, int right, int bottom, COLORREF colour, UINT how) {
        RECT r{left, top, right, bottom};
        SetTextColor(dc, colour);
        DrawTextW(dc, words, -1, &r, how | DT_NOPREFIX | (how & DT_WORDBREAK ? 0 : DT_SINGLELINE | DT_VCENTER));
    };

    const int left = px(kLeft), right = all.right - px(kRight), tabs = px(kHeader), rows = px(kHeader + kTabBar);
    fill(0, 0, all.right, all.bottom, kBack); // the x3 look: black, square, a blue edge
    fill(0, 0, px(4), all.bottom, kAccent);

    SelectObject(dc, title);
    text(L"x3GPS", left, 0, right, tabs, kAccent, DT_LEFT);
    SelectObject(dc, small_font);
    text(TEXT(X3GPS_VERSION), left, 0, right, tabs, kDim, DT_RIGHT);

    // The tabs, between the keys that change them.
    const int key = px(22), key_top = tabs + px(7), first = left + key + px(8), last = right - key - px(8);
    slant(left, key_top, left + key, key_top + key, kTrack);
    text(L"Q", left, key_top, left + key, key_top + key, kText, DT_CENTER);
    slant(right - key, key_top, right, key_top + key, kTrack);
    text(L"E", right - key, key_top, right, key_top + key, kText, DT_CENTER);
    fill(px(4), rows - px(1), all.right, rows, kTrack);
    SelectObject(dc, body);
    for (int t = 0; t < kTabCount; ++t) {
        const int from = first + (last - first) * t / kTabCount, to = first + (last - first) * (t + 1) / kTabCount;
        text(kTabs[t], from, tabs, to, rows - px(3), t == g_tab ? kText : kDim, DT_CENTER);
        if (t == g_tab)
            fill(from, rows - px(3), to, rows, kAccent);
    }

    for (int n = 0; n < rows_in(g_tab); ++n) {
        const Row& row = row_at(g_tab, n);
        const int top = rows + px(n * kRowHeight), bottom = rows + px((n + 1) * kRowHeight), middle = (top + bottom) / 2;
        const bool chosen = n == g_row, idle = (row.needs && !get(row.needs, 1)) || (row.arrows_only && get(L"arrows_look", 0) == 1);
        const COLORREF lit = idle ? kIdle : kAccent;
        const int value = value_of(row);
        if (chosen)
            fill(px(4), top, all.right, bottom, kChosen);
        text(row.label, left, top, right, bottom, idle ? kIdle : kText, DT_LEFT);

        if (row.act != Do::Nothing) {
            const wchar_t* state = row.act == Do::Drive && x3gps_auto() == kAutoOn ? L"On" : L"Enter";
            SelectObject(dc, small_font);
            const int wide = width(state) + px(26);
            slant(right - wide, middle - px(12), right, middle + px(12), chosen ? kAccent : kTrack);
            text(state, right - wide, top, right, bottom, chosen ? RGB(0, 0, 0) : kDim, DT_CENTER);
            SelectObject(dc, body);
        } else if (is_switch(row)) {
            const int start = right - px(46), half = px(10);
            slant(start, middle - half, right, middle + half, value ? lit : kTrack);
            const int knob = value ? right - px(24) : start + px(3);
            slant(knob, middle - half + px(3), knob + px(21), middle + half - px(3), value ? kText : kDim);
        } else if (row.choices && row.most < 4) { // few enough to show them all
            SelectObject(dc, small_font);
            int x = right;
            for (int c = row.most; c >= 0; --c) {
                const int wide = width(row.choices[c]) + px(22);
                if (c == value)
                    slant(x - wide, middle - px(13), x, middle + px(13), lit);
                text(row.choices[c], x - wide, top, x, bottom, c == value ? RGB(0, 0, 0) : kDim, DT_CENTER);
                x -= wide;
            }
            SelectObject(dc, body);
        } else if (row.choices) {
            text(L"›", left, top, right, bottom, chosen ? kText : kIdle, DT_RIGHT);
            const int name_right = right - px(16), name_left = name_right - width(row.choices[value]);
            text(row.choices[value], left, top, name_right, bottom, idle ? kIdle : kText, DT_RIGHT);
            const bool colours = row.choices == kArrowColours;
            if (colours)
                slant(name_left - px(32), middle - px(7), name_left - px(8), middle + px(7), x3gps_colour(value));
            text(L"‹", left, top, name_left - px(colours ? 40 : 8), bottom, chosen ? kText : kIdle, DT_RIGHT);
        } else {
            wchar_t number[24];
            std::swprintf(number, std::size(number), L"%d%ls", value, row.unit);
            text(number, left, top, right, bottom, idle ? kIdle : kText, DT_RIGHT);
            const int start = right - px(210), end = right - px(62);
            const int at = start + MulDiv(end - start, min(max(value, row.least), row.most) - row.least, row.most - row.least);
            fill(start, middle - px(2), end, middle + px(2), kTrack);
            fill(start, middle - px(2), at, middle + px(2), lit);
            slant(at - px(5), middle - px(8), at + px(5), middle + px(8), idle ? kIdle : kText);
        }
    }

    // What the chosen row does, then the keys.
    const Row& chosen = row_at(g_tab, g_row);
    const int foot = all.bottom - px(kFooter), help = foot - px(kHelp);
    fill(px(4), help, all.right, help + px(1), kTrack);
    SelectObject(dc, small_font);
    wchar_t about[200];
    describe(chosen, about, std::size(about));
    if (is_preset(chosen) && value_of(chosen) < 0)
        std::swprintf(about, std::size(about), L"Now a mix of your own. %ls", chosen.help);
    if (chosen.arrows_only && get(L"arrows_look", 0) == 1)
        std::swprintf(about, std::size(about), L"Does nothing for the line.");
    for (const Row& row : kRows)
        if (chosen.needs && row.setting && !std::wcscmp(row.setting, chosen.needs) && !value_of(row))
            std::swprintf(about, std::size(about), L"Does nothing while %ls is off.", row.label);
    text(about, left, help + px(9), right, foot, kText, DT_LEFT | DT_WORDBREAK);
    wchar_t open[32], hint[96];
    key_name(g_open_key, open, static_cast<int>(std::size(open)));
    std::swprintf(hint, std::size(hint), L"↑↓ move     ←→ change     Q E tabs     %ls close", open);
    text(hint, left, foot, right, all.bottom - px(4), kDim, DT_LEFT);

    SelectObject(dc, old_font);
    DeleteObject(title);
    DeleteObject(body);
    DeleteObject(small_font);
}

void paint(HDC screen)
{
    RECT all;
    GetClientRect(g_panel, &all);
    const HDC dc = CreateCompatibleDC(screen); // drawn off screen, then copied: no flicker
    const HBITMAP bitmap = CreateCompatibleBitmap(screen, all.right, all.bottom);
    const HGDIOBJ old_bitmap = SelectObject(dc, bitmap);
    draw(dc, all);
    BitBlt(screen, 0, 0, all.right, all.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old_bitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

LRESULT CALLBACK panel_proc(HWND window, UINT message, WPARAM w, LPARAM l)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT ps;
        paint(BeginPaint(window, &ps));
        EndPaint(window, &ps);
        return 0;
    }
    if (message == WM_APP) { // x3Console's button, from its thread
        show(!g_open);
        return 0;
    }
    if (message == WM_TIMER) { // follow the game's window, and go when it is no longer in front
        if (!game_in_front())
            show(false);
        else
            place();
        if (g_open && g_tab < 2) // these show what the game's side finds out
            InvalidateRect(window, nullptr, FALSE);
        return 0;
    }
    return DefWindowProcW(window, message, w, l);
}

// A letter meant for the game's menu, not for x3Console's line or a Windows key's shortcut.
bool letter_is_ours()
{
    return !IsWindowVisible(FindWindowW(L"x3Console", nullptr)) && GetAsyncKeyState(VK_LWIN) >= 0 && GetAsyncKeyState(VK_RWIN) >= 0;
}

// Every key press of the system passes here while the game runs; only the game's own are looked at.
// Keys the menu uses are kept from the game, so the arrows do not also steer.
LRESULT CALLBACK keys(int code, WPARAM w, LPARAM l)
{
    const auto& key = *reinterpret_cast<const KBDLLHOOKSTRUCT*>(l);
    if (code != HC_ACTION || (w != WM_KEYDOWN && w != WM_SYSKEYDOWN) || !game_in_front())
        return CallNextHookEx(nullptr, code, w, l);
    if (key.vkCode == g_open_key) {
        g_open_key = static_cast<UINT>(get(L"open_key", VK_HOME)); // a new key takes effect at the next press of the old one
        show(!g_open);
        return 1;
    }
    if (!g_open)
        return CallNextHookEx(nullptr, code, w, l);
    switch (key.vkCode) {
    case VK_UP: g_row = (g_row + rows_in(g_tab) - 1) % rows_in(g_tab); break;
    case VK_DOWN: g_row = (g_row + 1) % rows_in(g_tab); break;
    case VK_LEFT:
        change(row_at(g_tab, g_row), -1);
        hear(row_at(g_tab, g_row));
        break;
    case VK_RIGHT:
    case VK_RETURN:
        if (key.vkCode == VK_RETURN && row_at(g_tab, g_row).act != Do::Nothing)
            x3gps_do(row_at(g_tab, g_row).act);
        change(row_at(g_tab, g_row), 1);
        hear(row_at(g_tab, g_row));
        break;
    case 'Q':
    case 'E':
        if (!letter_is_ours())
            return CallNextHookEx(nullptr, code, w, l);
        g_tab = (g_tab + (key.vkCode == 'E' ? 1 : kTabCount - 1)) % kTabCount;
        g_row = 0;
        break;
    case VK_BACK:
    case VK_ESCAPE: show(false); return 1;
    default: return CallNextHookEx(nullptr, code, w, l);
    }
    InvalidateRect(g_panel, nullptr, FALSE);
    return 1;
}

void say(const char* format, ...)
{
    char text[160];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    x3console_print("x3gps", text);
}

// "gps menu" opens or closes the menu, "gps" lists the settings, "gps <setting>" shows one, "gps <setting> <value>" sets it, "gps preset <name>" the three switches, "gps style <name>" the arrows' look.
// "gps clear", "order", "nearest [kind]", "along [kind]" and "drive" do what the menu's rows of those names do.
// Runs on x3Console's thread: it only writes x3gps.ini, which the game's side reads as the menu's changes.
void gps_command(const char* args, void*)
{
    char word[32] = "", what[32] = "";
    const int got = std::sscanf(args, "%31s %31s", word, what);
    wchar_t name[32], value[32];
    std::swprintf(name, std::size(name), L"%hs", word);
    std::swprintf(value, std::size(value), L"%hs", what);
    if (!_wcsicmp(name, L"menu")) { // the menu belongs to its own thread
        PostMessageW(g_panel, WM_APP, 0, 0);
        return;
    }
    for (const Row& row : kRows)
        if (got >= 1 && row.act != Do::Nothing && !_wcsicmp(name, row.unit)) {
            for (int kind = 0; got == 2 && (row.act == Do::Nearest || row.act == Do::Along); ++kind) {
                if (kind == kPlaceKindCount) {
                    say("\x1b[31mno kind of place begins with %s\x1b[0m", what);
                    return;
                }
                if (!_wcsnicmp(kPlaceNames[kind], value, std::wcslen(value))) {
                    set(L"find_kind", kind);
                    say("looking for: %ls", kPlaceNames[kind]);
                    break;
                }
            }
            x3gps_do(row.act);
            say("%ls: asked for, x3gps.log says what came of it", row.label);
            return;
        }
    bool known = got < 1;
    for (const PresetSet* of : {&kRoutePresets, &kStylePresets}) {
        if (got >= 1 && _wcsicmp(name, of->word))
            continue;
        known = true;
        bool found = false;
        std::wstring names;
        for (int p = 0; p < of->count; ++p) {
            names += (p ? L", " : L"") + std::wstring(of->names[p]);
            if (got == 2 && !_wcsicmp(value, of->names[p])) {
                found = true;
                choose_preset(p, *of);
            }
        }
        if (got == 2 && !found)
            say("\x1b[31mno %ls named %s\x1b[0m", of->word, what);
        const int now = preset(*of);
        say("%ls = %ls  \x1b[2m(%ls)\x1b[0m", of->word, now < 0 ? L"custom" : of->names[now], names.c_str());
    }
    for (const Row& s : kRows) {
        if (!s.setting || (got >= 1 && _wcsicmp(name, s.setting)))
            continue;
        known = true;
        if (got == 2) {
            char* end = nullptr;
            const long to = std::strtol(what, &end, 10);
            if (end == what || *end) // "gps arrows on" would otherwise read as 0 and turn them off
                say("\x1b[31m%s is not a number\x1b[0m", what);
            else
                set(s.setting, to < s.least ? s.least : to > s.most ? s.most : static_cast<int>(to));
        }
        say("%ls = %d  \x1b[2m(%d to %d)\x1b[0m", s.setting, get(s.setting, s.otherwise), s.least, s.most);
    }
    if (!known)
        say("\x1b[31mno setting named %s\x1b[0m: type gps for the list", word);
    InvalidateRect(g_panel, nullptr, FALSE);
}

void menu_button(const char*, void*) { PostMessageW(g_panel, WM_APP, 0, 0); }

DWORD WINAPI menu_thread(void* self)
{
    ULONG_PTR shapes = 0;
    const Gdiplus::GdiplusStartupInput shapes_input;
    Gdiplus::GdiplusStartup(&shapes, &shapes_input, nullptr);
    WNDCLASSW type{};
    type.lpfnWndProc = &panel_proc;
    type.hInstance = static_cast<HINSTANCE>(self);
    type.lpszClassName = L"x3GPS";
    RegisterClassW(&type);
    // Never takes the focus or the mouse: the game stays the window in front.
    g_panel = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, type.lpszClassName,
                              L"x3GPS", WS_POPUP, 0, 0, kWidth, kHeight, nullptr, nullptr, type.hInstance, nullptr);
    if (!g_panel)
        return 0;
    SetLayeredWindowAttributes(g_panel, 0, 238, LWA_ALPHA);
    x3console_register("gps", "[setting] [value]", "x3GPS: lists its settings, shows or sets one (gps preset smart, gps style subtle), does something (gps clear, order, nearest food, along gas, drive), or opens its menu (gps menu)", &gps_command, nullptr);
    x3console_add_button("x3gps", "Open the menu", &menu_button, nullptr);
    g_open_key = static_cast<UINT>(get(L"open_key", VK_HOME));
    const HHOOK hook = SetWindowsHookExW(WH_KEYBOARD_LL, &keys, static_cast<HINSTANCE>(self), 0);
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0)
        DispatchMessageW(&message);
    if (hook)
        UnhookWindowsHookEx(hook);
    return 0;
}

} // namespace

void x3gps_menu(HINSTANCE self)
{
    if (HANDLE thread = CreateThread(nullptr, 0, &menu_thread, self, 0, nullptr))
        CloseHandle(thread);
}
