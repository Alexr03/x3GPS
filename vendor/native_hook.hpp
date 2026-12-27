// native_hook.hpp: hooks that see every script native call of the title, build 1.0.2.1, before the
// handler runs and after it has.
//
// Every native handler of this build keeps its call context in rsi, takes one lock they all share,
// and ends by jumping to that lock's "leave". A hook on the lock's "enter" therefore runs before each
// handler (the return address says which handler, rsi where its arguments are), and one on "leave"
// runs after it, when what the handler wrote can be read or changed. Nothing of the game is in this
// file: three addresses, and the hashes of the bytes the hooks replace (so another build is refused,
// not patched).
//
// Only one plugin can install it: a second one finds the bytes already replaced and gets false.
// `detour` is for the title functions the lock does not lead to; it takes the address and the hash
// from its caller.
#pragma once

#include <windows.h>
#include <psapi.h>

#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace native_hook {

constexpr std::uint32_t kImageSize = 0xB06D000;              // SizeOfImage of the 1.0.2.1 title
constexpr std::uint32_t kNativeLockRva = 0xAAD44E0;           // the lock every native handler takes first
constexpr std::uint32_t kLockEnterRva = 0x4B40;               // "enter" of the title's recursive lock
constexpr std::size_t kEnterStolen = 15;                      // whole instructions at its start
constexpr std::uint64_t kEnterHash = 0xf74285eee85eab5cULL;   // FNV-1a 64 of those bytes
constexpr std::uint32_t kLockLeaveRva = 0x4D9DAB0;            // "leave"
constexpr std::size_t kLeaveStolen = 6;                       // two instructions; the third is a relative jump
constexpr std::uint64_t kLeaveHash = 0xb8bc7d657ad0b291ULL;

// `return_address` says which handler (see in_handler); `ctx[0]` points at its argument cells (an
// entity handle or a vector takes two) and `ctx[1]` at the cell its result goes in. Called on the
// thread that called the native. The lock is taken by other code too: check the handler first,
// `ctx` is only a call context when it is one.
using Callback = void (*)(std::uintptr_t return_address, const std::uint64_t* const* ctx);

namespace detail {
inline bool matches(const std::uint8_t* at, std::size_t count, std::uint64_t expected)
{
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    for (std::size_t i = 0; i < count; ++i)
        hash = (hash ^ at[i]) * 0x100000001b3ULL;
    return hash == expected;
}

inline bool readable(const std::uint8_t* at, std::size_t count)
{
    MEMORY_BASIC_INFORMATION region{};
    return VirtualQuery(at, &region, sizeof region) && region.State == MEM_COMMIT && !(region.Protect & (PAGE_NOACCESS | PAGE_GUARD))
        && at + count <= static_cast<const std::uint8_t*>(region.BaseAddress) + region.RegionSize;
}
} // namespace detail

// Where the title's image is mapped, or 0. It is known by its size, or, when it is larger, by its
// code: the `count` bytes at `rva` have the hash `expected`. The native versions of larp-more-better
// 0.9 and Tequila 0.7 run a converted copy of the title with sections added behind it, so the size
// differs while the code stays where it was. (Found, and first fixed, by igorfradi in their fork.)
inline std::uintptr_t title_base(std::uint32_t rva, std::size_t count, std::uint64_t expected)
{
    HMODULE modules[1024];
    DWORD bytes = 0;
    if (!EnumProcessModules(GetCurrentProcess(), modules, sizeof modules, &bytes))
        return 0;
    for (DWORD i = 0; i < bytes / sizeof(HMODULE); ++i) {
        MODULEINFO info{};
        if (!GetModuleInformation(GetCurrentProcess(), modules[i], &info, sizeof info) || info.SizeOfImage < kImageSize)
            continue;
        const auto* code = static_cast<const std::uint8_t*>(info.lpBaseOfDll) + rva;
        if (info.SizeOfImage == kImageSize || (detail::readable(code, count) && detail::matches(code, count, expected)))
            return reinterpret_cast<std::uintptr_t>(info.lpBaseOfDll);
    }
    return 0;
}

// The size of the image mapped at `base`, as Windows has it.
inline std::uint32_t image_size(std::uintptr_t base)
{
    MODULEINFO info{};
    return GetModuleInformation(GetCurrentProcess(), reinterpret_cast<HMODULE>(base), &info, sizeof info) ? info.SizeOfImage : kImageSize;
}

// Whether `return_address` lies in the handler that starts at `handler_rva`. Handlers take the lock
// within their first 0x30 bytes and the closest two seen are 0x40 apart, so the window is 0x40: with
// 0x80, EVENTS_UI_POP_MESSAGE (0x60 behind PEEK_MESSAGE) was taken for PEEK_MESSAGE.
inline bool in_handler(std::uintptr_t base, std::uintptr_t return_address, std::uint32_t handler_rva)
{
    return return_address - base - handler_rva < 0x40;
}

namespace detail {

struct Frame {
    std::uintptr_t return_address;
    const std::uint64_t* const* ctx;
};
// The lock is recursive, so enters nest: what "leave" belongs to is the innermost one still open.
inline thread_local Frame frames[8];
inline thread_local int depth = 0;
inline Callback before = nullptr, after = nullptr;

inline void on_enter(std::uintptr_t return_address, const std::uint64_t* const* ctx)
{
    if (after) { // only "leave" counts back down, and it is hooked only when there is an `after`
        if (depth < 8)
            frames[depth] = {return_address, ctx};
        ++depth;
    }
    if (before)
        before(return_address, ctx);
}

inline void on_leave()
{
    if (depth <= 0)
        return; // entered before the hooks went in
    --depth;
    if (after && depth < 8)
        after(frames[depth].return_address, frames[depth].ctx);
}

// Executable memory within reach of a 32-bit relative jump from `target`.
inline std::uint8_t* alloc_near(std::uintptr_t target, std::size_t size)
{
    const std::uintptr_t low = target > 0x70000000 ? target - 0x70000000 : 0x10000, high = target + 0x70000000;
    for (std::uintptr_t a = low; a < high;) {
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(reinterpret_cast<void*>(a), &region, sizeof region))
            break;
        const auto begin = reinterpret_cast<std::uintptr_t>(region.BaseAddress);
        const std::uintptr_t start = (begin + 0xFFFF) & ~std::uintptr_t{0xFFFF}; // allocations start on 64 KiB
        if (region.State == MEM_FREE && start >= low && start + size <= begin + region.RegionSize)
            if (void* p = VirtualAlloc(reinterpret_cast<void*>(start), size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE))
                return static_cast<std::uint8_t*>(p);
        a = begin + region.RegionSize;
    }
    return nullptr;
}

// shortcut: the bytes are written while other threads run, and one that is inside them at that
// moment crashes the game at start; suspend the threads and check their rip if that is ever seen.
inline bool write_code(std::uint8_t* target, const std::uint8_t* patch, std::size_t count)
{
    DWORD old = 0;
    if (!VirtualProtect(target, count, PAGE_EXECUTE_READWRITE, &old))
        return false;
    std::memcpy(target, patch, count);
    VirtualProtect(target, count, old, &old);
    FlushInstructionCache(GetCurrentProcess(), target, count);
    return true;
}

// A stub in front of `target`: when rcx is the natives' lock it calls `callback` (with the return
// address and rsi, which on_leave ignores), then runs the `stolen` bytes the jump replaced and goes
// on behind them. Written at `stub`; returns where it ends.
inline std::uint8_t* emit_stub(std::uint8_t* stub, std::uintptr_t lock, void* callback, const std::uint8_t* target, std::size_t stolen)
{
    std::uint8_t* p = stub;
    auto bytes = [&p](std::initializer_list<std::uint8_t> b) { for (auto x : b) *p++ = x; };
    auto imm64 = [&p](std::uint64_t v) { std::memcpy(p, &v, 8); p += 8; };
    bytes({0x49, 0xBB}); imm64(lock);                                  // mov r11, native lock
    bytes({0x4C, 0x39, 0xD9});                                          // cmp rcx, r11
    bytes({0x75, 0x1E});                                                // jne pass
    bytes({0x51});                                                      // push rcx
    bytes({0x48, 0x83, 0xEC, 0x20});                                    // sub rsp, 20h
    bytes({0x48, 0x8B, 0x4C, 0x24, 0x28});                              // mov rcx, [rsp+28h]   the return address
    bytes({0x48, 0x89, 0xF2});                                          // mov rdx, rsi         the handler's context
    bytes({0x48, 0xB8}); imm64(reinterpret_cast<std::uint64_t>(callback)); // mov rax, callback
    bytes({0xFF, 0xD0});                                                // call rax
    bytes({0x48, 0x83, 0xC4, 0x20});                                    // add rsp, 20h
    bytes({0x59});                                                      // pop rcx
    std::memcpy(p, target, stolen); p += stolen;                        // pass: what the jump replaces
    bytes({0xFF, 0x25, 0, 0, 0, 0}); imm64(reinterpret_cast<std::uint64_t>(target) + stolen); // jmp back behind it
    return p;
}

} // namespace detail

// Puts `hook` in place of the title function at `target`, for functions the natives' lock does not
// lead to. `stolen` whole, position-independent instructions at its start (at least 5 bytes, hash
// `expected`) are replaced by a jump. Returns what to call for the original, or null when the bytes
// are not the expected ones or no memory is near enough.
inline void* detour(std::uintptr_t target, std::size_t stolen, std::uint64_t expected, void* hook)
{
    auto* at = reinterpret_cast<std::uint8_t*>(target);
    if (stolen < 5 || stolen > 16 || !detail::matches(at, stolen, expected))
        return nullptr;
    std::uint8_t* near_memory = detail::alloc_near(target, 64);
    if (!near_memory)
        return nullptr;
    std::uint8_t* p = near_memory;
    auto far_jump = [&p](std::uint64_t to) { // jmp [rip+0]
        const std::uint8_t op[6] = {0xFF, 0x25, 0, 0, 0, 0};
        std::memcpy(p, op, 6);
        std::memcpy(p + 6, &to, 8);
        p += 14;
    };
    far_jump(reinterpret_cast<std::uint64_t>(hook));   // near_memory: on to the hook
    std::uint8_t* original = p;
    std::memcpy(p, at, stolen);                        // then the original's first instructions...
    p += stolen;
    far_jump(target + stolen);                         // ...and back into it behind them

    std::uint8_t patch[16];
    std::memset(patch, 0x90, sizeof patch);
    patch[0] = 0xE9; // jmp rel32, to near_memory
    const auto distance = static_cast<std::int32_t>(near_memory - (at + 5));
    std::memcpy(patch + 1, &distance, 4);
    return detail::write_code(at, patch, stolen) ? original : nullptr;
}

// Installs the hooks. `before` runs ahead of each handler; `after`, if given, once it has finished.
inline bool install(std::uintptr_t base, Callback before, Callback after = nullptr)
{
    auto* enter = reinterpret_cast<std::uint8_t*>(base + kLockEnterRva);
    auto* leave = reinterpret_cast<std::uint8_t*>(base + kLockLeaveRva);
    if (!detail::matches(enter, kEnterStolen, kEnterHash) || !detail::matches(leave, kLeaveStolen, kLeaveHash))
        return false;
    std::uint8_t* stubs = detail::alloc_near(base + kLockLeaveRva, 256); // "leave" has room for a near jump only
    if (!stubs)
        return false;
    detail::before = before;
    detail::after = after;
    const std::uintptr_t lock = base + kNativeLockRva;
    std::uint8_t* leave_stub = detail::emit_stub(stubs, lock, &detail::on_enter, enter, kEnterStolen);

    std::uint8_t far_jump[kEnterStolen] = {0xFF, 0x25, 0, 0, 0, 0}; // jmp [rip+0]
    const auto to = reinterpret_cast<std::uint64_t>(stubs);
    std::memcpy(far_jump + 6, &to, 8);
    far_jump[14] = 0x90;
    if (!detail::write_code(enter, far_jump, kEnterStolen))
        return false;
    if (!after)
        return true;

    detail::emit_stub(leave_stub, lock, &detail::on_leave, leave, kLeaveStolen);
    std::uint8_t near_jump[kLeaveStolen] = {0xE9, 0, 0, 0, 0, 0x90}; // jmp rel32
    const auto distance = static_cast<std::int32_t>(leave_stub - (leave + 5));
    std::memcpy(near_jump + 1, &distance, 4);
    return detail::write_code(leave, near_jump, kLeaveStolen);
}

} // namespace native_hook
