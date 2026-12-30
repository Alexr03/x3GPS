// A check of the menu without the game: `ctest` in the build folder runs it. Its settings go to a
// file of its own in the temporary folder. "menu_test <folder>" also draws each tab there.
#include "../src/menu.cpp"

#include <string>

namespace {

std::wstring g_file;
int g_failed = 0;

void check(bool good, const char* what, const wchar_t* row = L"")
{
    if (!good) {
        std::printf("FAILED: %s %ls\n", what, row);
        ++g_failed;
    }
}

void picture(const std::wstring& folder, const wchar_t* name)
{
    const RECT all{0, 0, kWidth * 2, kHeight * 2};
    const HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
    const HBITMAP bitmap = CreateCompatibleBitmap(screen, all.right, all.bottom);
    const HGDIOBJ old = SelectObject(dc, bitmap);
    draw(dc, all);
    SelectObject(dc, old);
    CLSID png;
    CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png); // GDI+'s own PNG encoder
    const std::wstring file = folder + L"\\x3gps-menu-" + name + L".png";
    check(Gdiplus::Bitmap(bitmap, nullptr).Save(file.c_str(), &png) == Gdiplus::Ok, "could not write", file.c_str());
    DeleteObject(bitmap);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
}

} // namespace

const wchar_t* x3gps_ini() { return g_file.c_str(); }
Do g_did = Do::Nothing;
void x3gps_do(Do what) { g_did = what; }
int x3gps_find_metres() { return 640; }
COLORREF x3gps_colour(int which) { return kColourLooks[which]; }
int x3gps_stops() { return kStopsOn; }
int x3gps_auto() { return kAutoOff; }
int g_said_voice = -1, g_said_volume = -1, g_said_clip = -1; // what the menu had said last
bool g_speaking = false;
bool voice_busy() { return g_speaking; }
void voice_say(int voice, int volume, int clip, int) { g_said_voice = voice, g_said_volume = volume, g_said_clip = clip; }

int wmain(int count, wchar_t** args)
{
    wchar_t folder[MAX_PATH];
    GetTempPathW(MAX_PATH, folder);
    g_file = std::wstring(folder) + L"x3gps-menu-test-" + std::to_wstring(GetCurrentProcessId()) + L".ini";

    check(preset() == 1, "a fresh install is not on Smart");
    for (const Row& row : kRows) {
        check(value_of(row) == row.otherwise, "does not start at its default:", row.label);
        for (int by : {1, -1})
            for (int i = 0; i < 40; ++i) {
                change(row, by);
                check(value_of(row) >= row.least && value_of(row) <= row.most, "left its range:", row.label);
            }
        if (row.act != Do::Nothing) {
            check(row.unit && !row.setting, "is an action without a name for the console:", row.label);
            continue;
        }
        if (!row.choices && !is_switch(row)) {
            check(value_of(row) == row.least, "does not stop at its least:", row.label);
            set(row.setting, row.least + 1); // off the steps, as the console can put it
            change(row, -1);
            check(value_of(row) == row.least, "does not step back onto its steps:", row.label);
        }
        if (row.setting)
            set(row.setting, 9999);
        value_of(row); // a value no menu wrote
        check(!row.choices || value_of(row) <= row.most, "takes a choice it has no name for:", row.label);
        if (row.setting)
            set(row.setting, row.otherwise);
    }
    for (int p = 0; p < kPresetCount; ++p) {
        choose_preset(p);
        check(preset() == p, "is not the preset chosen:", kPresets[p].name);
    }
    for (int p = 0; p < kStyleCount; ++p) {
        choose_preset(p, kStylePresets);
        check(preset(kStylePresets) == p, "is not the style chosen:", kStyles[p].name);
    }
    gps_command("style subtle", nullptr);
    check(preset(kStylePresets) == 0 && get(L"arrows_opacity", 0) == 50 && preset() == kPresetCount - 1, "the console does not set the style alone");
    set(L"arrows_opacity", 70);
    check(preset(kStylePresets) < 0, "a mix of one's own is taken for a style");
    gps_command("style normal", nullptr);
    choose_preset(1);
    gps_command("arrows_spacing 99", nullptr);
    check(get(L"arrows_spacing", 0) == 10, "the console's value is not held to the range");
    set(L"arrows_spacing", 5);
    gps_command("clear", nullptr);
    check(g_did == Do::Clear, "the console's clear does nothing");
    gps_command("nearest gas", nullptr);
    check(g_did == Do::Nearest && get(L"find_kind", 0) == 1, "the console does not find a kind of place by name");
    g_did = Do::Nothing;
    gps_command("along nonsense", nullptr);
    check(g_did == Do::Nothing, "the console looks for a kind of place there is not");
    set(L"find_kind", 0);

    for (const Row& row : kRows)
        if (row.setting && !std::wcscmp(row.setting, L"voice")) {
            change(row, 1);
            hear(row);
            check(g_said_voice == 2 && g_said_volume == 20 && g_said_clip == kClipStart, "a voice chosen does not say a line in it");
            set(L"voice", 1);
            g_said_clip = -1;
        } else {
            hear(row);
            check((g_said_clip >= 0) == (row.setting && !std::wcsncmp(row.setting, L"voice", 5)), "speaks for the wrong option:", row.label);
            check(g_said_clip <= kClipChime, "says a direction for a change:", row.label);
            g_said_clip = -1;
            g_speaking = true;
            hear(row);
            check(g_said_clip < 0, "cuts off what is being said:", row.label);
            g_speaking = false;
        }

    ULONG_PTR shapes = 0;
    const Gdiplus::GdiplusStartupInput input;
    Gdiplus::GdiplusStartup(&shapes, &input, nullptr);
    if (count > 1) {
        set(L"minimap_zoom_driving", 70);
        for (g_tab = 0; g_tab < kTabCount; ++g_tab)
            g_row = g_tab == 1 ? 3 : 0, picture(args[1], kTabs[g_tab]);
        g_tab = 2, g_row = 3;
        set(L"arrows", 0);
        picture(args[1], L"off");
    }
    Gdiplus::GdiplusShutdown(shapes);
    DeleteFileW(g_file.c_str());
    std::puts(g_failed ? "menu: failed" : "menu: ok");
    return g_failed != 0;
}
