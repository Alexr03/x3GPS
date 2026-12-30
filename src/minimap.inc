// --- the minimap's place and size ---
//
// The HUD's minimap is one of the game's own UI objects (native code, no Scaleform). It sits in a stack
// at the bottom left that holds the map, its frame and what the game shows with it; the stack is in a
// content box, and that is the one thing in a region of the screen. Read in 1.0.2.1 on 2026-12-30:
// - the stack's margins move all of it;
// - the size is the content box's scale. That is how the game scales a region: once a region is laid out it
//   takes over its child's scale for the drawing. A scale anywhere else moves the layout, not the picture.
// The game puts the scale back to its own each time it lays the region out, so ours is set again right
// then, before anything is drawn. The game's own values are kept, and return with the default settings.
constexpr std::uint32_t kMinimapUpdateRva = 0xB83EC0; // (element): the HUD minimap's own update, UI thread
constexpr std::uint8_t kMinimapUpdateCode[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCE}; // whole instructions
constexpr std::uint32_t kRegionLaidOutRva = 0x76C1B0; // (region): takes over its child's scale
constexpr std::uint8_t kRegionLaidOutCode[] = {0x56, 0x48, 0x83, 0xEC, 0x50}; // whole instructions
constexpr std::uint32_t kUiRegionRva = 0x6312440; // the vtable of a region
constexpr std::size_t kUiMoved = 0xA8 / 8;        // in a vtable: (object) has it and all in it placed again
constexpr std::size_t kUiLeft = 0x30, kUiBottom = 0x3C, kUiAcross = 0x60, kUiDown = 0x64, kUiParent = 0x70, kUiSlot = 0xA0,
                      kUiSize = 0xB0, kUiScale = 0x108, kUiChildren = 0x16C;
// In the UI's units (2160 to the screen's height): the game's gaps to the screen's edges, the map, and the
// map with the room above it for what the game stacks there.
constexpr float kGapLeft = 64, kGapBottom = 56, kMapWide = 604, kMapHigh = 336 + 153;

struct MapPlace {
    float right, up, scale;
};
// Across and up are percent of the room there is, so the map cannot leave the screen.
MapPlace minimap_place(float screen_wide, float screen_high, int across, int up, int size)
{
    const float scale = static_cast<float>(size) / 100.0f;
    const float right = (std::max)(0.0f, screen_wide - 2 * kGapLeft - kMapWide * scale);
    const float top = (std::max)(0.0f, screen_high - 2 * kGapBottom - kMapHigh * scale);
    return {right * static_cast<float>(across) / 100.0f, top * static_cast<float>(up) / 100.0f, scale};
}

std::atomic<int> g_place_across{0}, g_place_up{0}, g_place_size{100}; // the settings, for the UI's thread
std::atomic<bool> g_place_failed{false};
using UiCall = void (*)(std::uint8_t*);
UiCall g_minimap_update = nullptr, g_region_laid_out = nullptr;
// What is moved now. The fields are the stack's left and bottom margin and the content's scale.
struct {
    std::uint8_t *region = nullptr, *content = nullptr, *stack = nullptr;
    float wide = 0, high = 0; // the screen
    float was[4]{}, put[4]{}; // the game's values, and those written
} g_place;

template <class T> T& ui(std::uint8_t* object, std::size_t at)
{
    return *reinterpret_cast<T*>(object + at);
}

// Finds the parts from the map's element up. False when the HUD is not built as expected.
bool find_place(std::uint8_t* element)
{
    std::uint8_t *stack = nullptr, *content = nullptr, *region = element;
    for (int i = 0; region && ui<std::uintptr_t>(region, 0) != g_base + kUiRegionRva; ++i) {
        if (i == 12)
            return false;
        stack = content, content = region, region = ui<std::uint8_t*>(region, kUiParent);
    }
    if (!region || !stack || stack == element || ui<std::uint32_t>(region, kUiChildren) != 1 || ui<std::uint32_t>(content, kUiChildren) != 1)
        return false;
    for (std::uint8_t* object : {content, stack})
        if (ui<std::int32_t>(object, kUiAcross) != 0 || ui<std::int32_t>(object, kUiDown) != 2) // left, bottom
            return false;
    std::uint8_t* top = region;
    for (int i = 0; i < 12 && ui<std::uint8_t*>(top, kUiParent); ++i)
        top = ui<std::uint8_t*>(top, kUiParent);
    const float wide = ui<float>(top, kUiSize), high = ui<float>(top, kUiSize + 4);
    if (!(wide >= 640 && wide <= 20000 && high >= 640 && high <= 20000))
        return false;
    g_place.wide = wide, g_place.high = high;
    if (g_place.stack != stack || g_place.content != content) {
        const float now[4] = {ui<float>(stack, kUiLeft), ui<float>(stack, kUiBottom), ui<float>(content, kUiScale), ui<float>(content, kUiScale + 4)};
        std::copy(now, now + 4, g_place.was);
        std::copy(now, now + 4, g_place.put);
        log("minimap: found in the HUD, margins %.1f and %.1f, scale %.2f, on a screen of %.0f x %.0f", now[0], now[1], now[2], wide, high);
    }
    g_place.region = region, g_place.content = content, g_place.stack = stack;
    return true;
}

// Writes what the settings ask for, where it is not there already. True when it wrote.
bool put_place()
{
    std::uint8_t *stack = g_place.stack, *content = g_place.content;
    float* field[4] = {&ui<float>(stack, kUiLeft), &ui<float>(stack, kUiBottom), &ui<float>(content, kUiScale), &ui<float>(content, kUiScale + 4)};
    float(&was)[4] = g_place.was;
    for (int i = 0; i < 4; ++i)
        if (*field[i] != g_place.put[i]) // the game wrote it since: its new own value
            was[i] = *field[i];
    float want[4] = {was[0], was[1], was[2], was[3]};
    const int across = g_place_across, up = g_place_up, size = g_place_size;
    const float slot = ui<float>(stack, kUiSlot + 4); // the height the stack is at the bottom of
    if ((across || up || size != 100) && slot > 0 && was[2] > 0.01f && was[3] > 0.01f) {
        const MapPlace place = minimap_place(g_place.wide, g_place.high, across, up, size);
        const float left = ui<float>(content, kUiLeft);
        want[2] = was[2] * place.scale, want[3] = was[3] * place.scale;
        // The scale multiplies the margins too, and works from the region's top left.
        want[0] = ((left + was[0]) * was[2] + place.right) / want[2] - left;
        want[1] = slot - ((slot - was[1]) * was[3] - place.up) / want[3];
    }
    bool wrote = false;
    for (int i = 0; i < 4; ++i) {
        wrote |= *field[i] != want[i];
        *field[i] = g_place.put[i] = want[i];
    }
    if (wrote)
        (*reinterpret_cast<UiCall**>(content))[kUiMoved](content);
    return wrote;
}

// The game's objects, so under a guard: after a fault the options do nothing more. `element` is null when
// the region was laid out.
void place_minimap(std::uint8_t* element)
{
    if (g_place_failed)
        return;
    __try {
        if (element && !find_place(element))
            g_place.region = nullptr;
        else if (put_place() && element)
            g_region_laid_out(g_place.region);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_place_failed = true;
        log("minimap: the HUD's objects were not there to change: no moving or resizing until the next start");
    }
}

void minimap_update_hook(std::uint8_t* element)
{
    while (!g_minimap_update)
        _mm_pause();
    g_minimap_update(element);
    if (g_region_laid_out)
        place_minimap(element);
}
void region_laid_out_hook(std::uint8_t* region)
{
    while (!g_region_laid_out)
        _mm_pause();
    if (region == g_place.region)
        place_minimap(nullptr);
    g_region_laid_out(region);
}

void install_minimap()
{
    if (!is_code(kMinimapUpdateRva, kMinimapUpdateCode, sizeof kMinimapUpdateCode) || !is_code(kRegionLaidOutRva, kRegionLaidOutCode, sizeof kRegionLaidOutCode)) {
        log("minimap: the HUD's code is not as expected: no moving or resizing");
        return;
    }
    g_region_laid_out = reinterpret_cast<UiCall>(native_hook::detour(g_base + kRegionLaidOutRva, sizeof kRegionLaidOutCode,
        fnv(kRegionLaidOutCode, sizeof kRegionLaidOutCode), reinterpret_cast<void*>(&region_laid_out_hook)));
    if (g_region_laid_out)
        g_minimap_update = reinterpret_cast<UiCall>(native_hook::detour(g_base + kMinimapUpdateRva, sizeof kMinimapUpdateCode,
            fnv(kMinimapUpdateCode, sizeof kMinimapUpdateCode), reinterpret_cast<void*>(&minimap_update_hook)));
    if (!g_minimap_update)
        log("minimap: could not hook %x: no moving or resizing", g_region_laid_out ? kMinimapUpdateRva : kRegionLaidOutRva);
}

// Five times a second: the settings, for the UI's thread. One out of range is the game's own.
void minimap_settings()
{
    auto setting = [](const wchar_t* name, int otherwise, int least, int most) {
        const int value = ini_int(name, otherwise);
        return value < least || value > most ? otherwise : value;
    };
    const int across = setting(L"minimap_across", 0, 0, 100), up = setting(L"minimap_up", 0, 0, 100), size = setting(L"minimap_size", 100, 50, 200);
    if (across != g_place_across || up != g_place_up || size != g_place_size)
        log("minimap: %d %% right, %d %% up, size %d %%", across, up, size);
    g_place_across = across, g_place_up = up, g_place_size = size;
}

// --- north up ---
//
// The minimap manager holds the heading the map is locked at (read in 1.0.2.1 on 2026-12-30): -360 is
// none, the map turns with the player. A mission may lock it itself, at any heading: that is left alone.
constexpr std::size_t kLockedHeading = 0x450;
constexpr std::int16_t kTurnsWithYou = -360;
bool g_north_put = false;

void keep_north(std::int16_t& heading, bool on)
{
    if (on && heading == kTurnsWithYou)
        heading = 0, g_north_put = true;
    else if (!on && g_north_put) {
        if (heading == 0)
            heading = kTurnsWithYou;
        g_north_put = false;
    }
}
void north(std::uint32_t manager_rva)
{
    const bool on = option(L"minimap_north", false);
    __try {
        if (auto* manager = *reinterpret_cast<std::uint8_t**>(g_base + manager_rva))
            keep_north(ui<std::int16_t>(manager, kLockedHeading), on);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

