// A check of how the title is found when a runner's converted copy of it is larger than the original,
// without the game: this program makes itself that large and puts the bytes looked for in its own image.
#include "native_hook.hpp"

#include <cstdio>

namespace {
std::uint8_t g_filler[native_hook::kImageSize + 0x100000]; // uninitialised: takes no room in the file
constexpr std::uint32_t kRva = 0x2A780B0;
constexpr std::uint8_t kCode[] = {1, 2, 3, 4, 5, 6, 7, 8};

int g_failed = 0;
void expect(bool good, const char* what)
{
    if (!good) {
        std::printf("FAILED: %s\n", what);
        ++g_failed;
    }
}
} // namespace

int main()
{
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    for (const std::uint8_t b : kCode)
        hash = (hash ^ b) * 0x100000001b3ULL;
    const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    auto* at = reinterpret_cast<std::uint8_t*>(base + kRva);
    expect(at > g_filler && at < g_filler + sizeof g_filler, "the place looked at is in the filler");

    expect(native_hook::title_base(kRva, sizeof kCode, hash) == 0, "a large image with other code is not the title");
    std::memcpy(at, kCode, sizeof kCode);
    expect(native_hook::title_base(kRva, sizeof kCode, hash) == base, "a larger image with the title's code is the title");
    expect(native_hook::image_size(base) > native_hook::kImageSize, "its real size is read");

    void* reserved = VirtualAlloc(nullptr, 0x1000, MEM_RESERVE, PAGE_NOACCESS);
    expect(!native_hook::detail::readable(static_cast<std::uint8_t*>(reserved), 8), "memory that is not there is not read");
    if (!g_failed)
        std::printf("title: all good\n");
    return g_failed;
}
