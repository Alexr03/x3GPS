// x3GPS's settings in VISE's menu: a page under "Extensions & Custom Menus" of vise-menu.asi, using
// its extension API (the same table as VISE's sdk/examples/custom_menu_plugin.cpp). Each change is
// written to x3gps.ini, which x3gps.cpp reads again twice a second, so nothing else has to be told.
#include "x3gps.hpp"

#include <cstdint>
#include <cstddef>
#include <cwchar>
#include <iterator>

#include <vise.h>

namespace {

// vise-menu's extension table, as far as these rows need it.
struct MenuExt {
    uint32_t size;
    uint16_t abi_major, abi_minor;
    vise_status_t (VISE_CALL* register_submenu)(const char* page, const char* title, const char* description, uint64_t* out);
    void* unregister_submenu;
    void* register_action;
    vise_status_t (VISE_CALL* register_toggle)(const char* page, const char* label, const char* description, int32_t initial,
                                               void (VISE_CALL* fn)(void*, int32_t), void* user, uint64_t* out);
    void* unregister_item;
    vise_status_t (VISE_CALL* set_toggle_state)(uint64_t handle, int32_t on);
    void* is_menu_open;
    vise_status_t (VISE_CALL* register_int)(const char* page, const char* label, const char* description, int32_t initial,
                                            int32_t min, int32_t max, int32_t step, void (VISE_CALL* fn)(void*, int32_t), void* user, uint64_t* out);
    void* register_float;
    vise_status_t (VISE_CALL* register_list)(const char* page, const char* label, const char* description, const char* const* options,
                                             uint32_t count, int32_t initial, void (VISE_CALL* fn)(void*, int32_t), void* user, uint64_t* out);
    void* register_header;
    void* set_int;
    void* set_float;
    vise_status_t (VISE_CALL* set_list_index)(uint64_t handle, int32_t index);
};

constexpr const char* kPage = "x3gps";

struct Row {
    const wchar_t* key;
    int otherwise;
};
constexpr Row kIgnoreOneWay{L"ignore_one_way", 1}, kBestSide{L"best_side", 1}, kShortest{L"shortest_distance", 0},
    kHighways{L"avoid_highways", 1}, kZoomFoot{L"minimap_zoom", 100}, kZoomDriving{L"minimap_zoom_driving", 100};

int get(const Row& row) { return static_cast<int>(GetPrivateProfileIntW(L"x3gps", row.key, row.otherwise, x3gps_ini())); }

void put(const Row& row, int value)
{
    wchar_t text[16];
    std::swprintf(text, std::size(text), L"%d", value);
    WritePrivateProfileStringW(L"x3gps", row.key, text, x3gps_ini());
}

// A preset is the three switches at once, in kSwitches' order; the list's last choice, Custom, is
// what is shown when the switches match none.
const Row* const kSwitches[] = {&kIgnoreOneWay, &kBestSide, &kShortest};
struct Preset {
    const char* name;
    int values[3];
};
constexpr Preset kPresets[] = {
    {"Default", {0, 0, 0}}, // the game's own routes
    {"Smart", {1, 1, 0}},
    {"Shortest", {1, 1, 1}},
    {"Legal", {0, 1, 0}},
};
constexpr int kCustom = static_cast<int>(std::size(kPresets));

const MenuExt* g_ext = nullptr;
uint64_t g_preset_row = 0, g_switch_rows[3] = {};
bool g_syncing = false; // the menu may call back for a change made here

int current_preset()
{
    for (int i = 0; i < kCustom; ++i)
        if (get(*kSwitches[0]) == kPresets[i].values[0] && get(*kSwitches[1]) == kPresets[i].values[1] && get(*kSwitches[2]) == kPresets[i].values[2])
            return i;
    return kCustom;
}

void VISE_CALL on_toggle(void* row, int32_t on)
{
    put(*static_cast<const Row*>(row), on ? 1 : 0);
    if (!g_syncing && g_ext && g_preset_row) {
        g_syncing = true;
        g_ext->set_list_index(g_preset_row, current_preset());
        g_syncing = false;
    }
}
void VISE_CALL on_value(void* row, int32_t value) { put(*static_cast<const Row*>(row), value); }

void VISE_CALL on_preset(void*, int32_t index)
{
    if (g_syncing || index < 0 || index >= kCustom || !g_ext)
        return;
    g_syncing = true;
    for (int i = 0; i < 3; ++i) {
        put(*kSwitches[i], kPresets[index].values[i]);
        g_ext->set_toggle_state(g_switch_rows[i], kPresets[index].values[i]);
    }
    g_syncing = false;
}

const MenuExt* find_menu()
{
    HMODULE menu = GetModuleHandleW(L"vise-menu.asi");
    auto* get_ext = menu ? reinterpret_cast<const MenuExt* (VISE_CALL*)()>(GetProcAddress(menu, "vise_menu_get_ext_v1")) : nullptr;
    const MenuExt* ext = get_ext ? get_ext() : nullptr;
    if (!ext || ext->abi_major != 1 || ext->size < offsetof(MenuExt, set_list_index) + sizeof(void*))
        return nullptr;
    return ext;
}

bool attach(const MenuExt* ext)
{
    static const char* const kHighwayChoices[] = {"Off", "Bicycles, scooters", "Always"};
    uint64_t handle = 0;
    if (ext->register_submenu(kPage, "x3GPS", "Better GPS routes and minimap zoom. Saved in x3gps.ini.", &handle) != VISE_OK)
        return false;
    g_ext = ext;
    static const char* const kPresetChoices[] = {kPresets[0].name, kPresets[1].name, kPresets[2].name, kPresets[3].name, "Custom"};
    ext->register_list(kPage, "Preset", "The three route switches below at once. Custom: your own mix.", kPresetChoices, kCustom + 1, current_preset(), &on_preset, nullptr, &g_preset_row);
    const char* const labels[] = {"Allow wrong-way roads", "Route to the better side of the pin", "Shortest distance, not quickest"};
    const char* const notes[] = {"The route may go against one-way streets.", "Try points around the pin and take a much shorter route.", "Plan by metres instead of time."};
    for (int i = 0; i < 3; ++i)
        ext->register_toggle(kPage, labels[i], notes[i], get(*kSwitches[i]), &on_toggle, const_cast<Row*>(kSwitches[i]), &g_switch_rows[i]);
    const int highways = get(kHighways);
    ext->register_list(kPage, "Avoid highways", "Keep routes off highways.", kHighwayChoices, 3, highways < 0 || highways > 2 ? 1 : highways, &on_value, const_cast<Row*>(&kHighways), &handle);
    ext->register_int(kPage, "Minimap zoom on foot", "Percent of the game's own: 200 is twice as close.", get(kZoomFoot), 30, 300, 10, &on_value, const_cast<Row*>(&kZoomFoot), &handle);
    ext->register_int(kPage, "Minimap zoom driving", "The same while in a vehicle.", get(kZoomDriving), 30, 300, 10, &on_value, const_cast<Row*>(&kZoomDriving), &handle);
    return true;
}

} // namespace

// Called on every tick: vise-menu may load after this plugin, so look for it once a second until the page is mounted.
void x3gps_menu_tick()
{
    static bool mounted = false;
    static ULONGLONG tried = 0;
    const ULONGLONG now = GetTickCount64();
    if (mounted || now - tried < 1000)
        return;
    tried = now;
    if (const MenuExt* ext = find_menu())
        mounted = attach(ext);
}
