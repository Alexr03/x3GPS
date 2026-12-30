// A check of moving and resizing the minimap, without the game: `ctest` in the build folder runs it.
// The HUD's objects are made up here, with the fields minimap.inc uses.
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "native_hook.hpp"

namespace {

std::uintptr_t g_base = 0;
void log(const char*, ...) {}
int g_across = 0, g_up = 0, g_size = 100;
int ini_int(const wchar_t* name, int) { return name[8] == L'a' ? g_across : name[8] == L'u' ? g_up : g_size; }
bool option(const wchar_t*, bool otherwise) { return otherwise; }
bool is_code(std::uint32_t, const void*, std::size_t) { return false; }
constexpr std::uint64_t fnv(const std::uint8_t*, std::size_t) { return 0; }
#include "minimap.inc"

int g_failed = 0;
void expect(bool good, const char* what)
{
    if (!good) {
        std::printf("FAILED: %s\n", what);
        ++g_failed;
    }
}
bool near_to(float a, float b) { return std::fabs(a - b) < 0.05f; }

int g_moved = 0;
void moved(std::uint8_t*) { ++g_moved; }
void* g_region_type[64];
void* g_other_type[64];

// screen > region > content > stack > group > the map's element
struct Hud {
    alignas(8) std::uint8_t object[6][0x200]{};
    std::uint8_t *top = object[0], *region = object[1], *content = object[2], *stack = object[3], *element = object[5];
    Hud(float wide, float high)
    {
        for (int i = 0; i < 6; ++i) {
            ui<void*>(object[i], 0) = i == 1 ? g_region_type : g_other_type;
            ui<std::uint8_t*>(object[i], kUiParent) = i ? object[i - 1] : nullptr;
            ui<std::uint32_t>(object[i], kUiChildren) = i == 3 ? 3 : 1;
            ui<std::int32_t>(object[i], kUiDown) = 2;
            ui<float>(object[i], kUiScale) = ui<float>(object[i], kUiScale + 4) = 1;
        }
        ui<float>(top, kUiSize) = wide, ui<float>(top, kUiSize + 4) = high;
        ui<float>(content, kUiLeft) = 64, ui<float>(content, kUiBottom) = 56;
        ui<float>(stack, kUiSlot + 4) = 648;
    }
    float margin(std::size_t at) { return ui<float>(stack, at); }
    float scale() { return ui<float>(content, kUiScale); }
    // Where the game's layout puts the map's left and bottom, from the screen's bottom left corner.
    float left() { return (ui<float>(content, kUiLeft) + margin(kUiLeft)) * scale(); }
    float bottom() { return 56 + 648 - (648 - margin(kUiBottom)) * scale(); }
};
void settings(int across, int up, int size)
{
    g_across = across, g_up = up, g_size = size;
    minimap_settings();
}
float g_drawn = 0;
void laid_out(std::uint8_t* region) { g_drawn = region == g_place.region ? ui<float>(g_place.content, kUiScale) : -1; }

} // namespace

int main()
{
    g_other_type[kUiMoved] = reinterpret_cast<void*>(&moved);
    g_base = reinterpret_cast<std::uintptr_t>(&g_region_type) - kUiRegionRva;
    g_minimap_update = [](std::uint8_t*) {};
    g_region_laid_out = &laid_out;

    for (float wide : {3840.0f, 5160.0f, 2880.0f}) // 16:9, 21:9, 4:3
        for (int size : {50, 100, 200})
            for (int across : {0, 100})
                for (int up : {0, 100}) {
                    Hud hud(wide, 2160);
                    settings(across, up, size);
                    minimap_update_hook(hud.element);
                    const float s = static_cast<float>(size) / 100;
                    expect(near_to(hud.scale(), s), "the size is not the setting's");
                    expect(near_to(hud.left(), across ? wide - 64 - 604 * s : 64), "is not at its side of the screen");
                    expect(near_to(hud.bottom(), up ? 2160 - 56 - 489 * s : 56), "is not at the bottom or the top");
                    expect(near_to(g_drawn, s), "the drawing does not follow the size");
                    settings(0, 0, 100);
                    minimap_update_hook(hud.element);
                    expect(hud.margin(kUiLeft) == 0 && hud.margin(kUiBottom) == 0 && hud.scale() == 1, "the game's values do not come back exactly");
                }

    Hud hud(5160, 2160);
    g_moved = 0;
    minimap_update_hook(hud.element);
    expect(!g_moved, "touches the HUD with the default settings");
    settings(50, 0, 150);
    minimap_update_hook(hud.element);
    minimap_update_hook(hud.element);
    expect(g_moved == 1, "writes again when nothing changed");
    const float left = hud.left();
    ui<float>(hud.content, kUiScale) = ui<float>(hud.content, kUiScale + 4) = 1; // the game lays the region out
    region_laid_out_hook(hud.region);
    expect(near_to(hud.scale(), 1.5f) && near_to(g_drawn, 1.5f) && near_to(hud.left(), left), "the size is lost when the game lays the region out");
    ui<float>(hud.stack, kUiLeft) = 10; // the game moves it itself
    minimap_update_hook(hud.element);
    expect(near_to(hud.left(), left + 10), "the game's new margin is not built on");
    settings(0, 0, 100);
    minimap_update_hook(hud.element);
    expect(hud.margin(kUiLeft) == 10 && hud.margin(kUiBottom) == 0 && hud.scale() == 1, "the game's new margin does not come back");

    settings(0, 50, 100);
    Hud again(5160, 2160); // the HUD is built anew elsewhere
    ui<float>(again.stack, kUiLeft) = 20;
    minimap_update_hook(again.element);
    expect(near_to(again.left(), 84), "takes a new HUD's margins from the old one");
    expect(hud.margin(kUiLeft) == 10, "writes to the old HUD");

    auto untouched = [](Hud& odd, const char* what) {
        g_moved = 0;
        minimap_update_hook(odd.element);
        expect(!g_moved && odd.margin(kUiBottom) == 0 && odd.scale() == 1 && !g_place.region, what);
    };
    Hud no_region(5160, 2160), right(5160, 2160), more(5160, 2160), odd_screen(300, 200);
    ui<void*>(no_region.region, 0) = g_other_type;
    untouched(no_region, "moves something outside a region");
    ui<std::int32_t>(right.stack, kUiAcross) = 2;
    untouched(right, "moves a stack that is not at the left");
    ui<std::uint32_t>(more.region, kUiChildren) = 2;
    untouched(more, "scales a region that holds more than the map");
    untouched(odd_screen, "believes an odd screen size");

    settings(101, -1, 300);
    expect(!g_place_across && !g_place_up && g_place_size == 100, "a setting out of range is not the game's own");

    std::int16_t heading = -360;
    keep_north(heading, true);
    expect(heading == 0, "does not lock north up");
    keep_north(heading, false);
    expect(heading == -360, "does not let the map turn again");
    heading = 90; // a mission's
    keep_north(heading, true);
    keep_north(heading, false);
    expect(heading == 90, "changes a mission's heading");
    heading = 0;
    keep_north(heading, false);
    expect(heading == 0, "lets go of a mission's north");

    settings(50, 50, 100);
    g_place_failed = false;
    minimap_update_hook(reinterpret_cast<std::uint8_t*>(16));
    expect(g_place_failed, "a fault is not caught");

    std::puts(g_failed ? "minimap: failed" : "minimap: ok");
    return g_failed != 0;
}
