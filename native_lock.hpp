// Addresses of the title's native-call lock, build 1.0.2.1. Every native handler takes this one
// lock first; x3gps.cpp takes it the same way when it starts a route itself, and lets go of it if a
// handler faulted while holding it. Hooks and ticks come from VISE.
#pragma once

#include <cstdint>

namespace native_lock {

constexpr std::uint32_t kImageSize = 0xB06D000;      // SizeOfImage of the 1.0.2.1 title
constexpr std::uint32_t kNativeLockRva = 0xAAD44E0;  // the lock every native handler takes first
constexpr std::uint32_t kLockEnterRva = 0x4B40;      // "enter" of the title's recursive lock
constexpr std::uint32_t kLockLeaveRva = 0x4D9DAB0;   // "leave"

} // namespace native_lock
