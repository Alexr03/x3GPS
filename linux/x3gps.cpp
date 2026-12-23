// x3GPS for PengVIn (Linux native mod, ABI v1.6): makes the map's GPS take the
// shortest way to a waypoint, lays arrows on the road along the route, and lets
// you set the minimap's zoom.
//
// Native Linux port of the Windows mod x3GPS 0.3.2 by Alexr03 (MIT). The title's
// code is the same Xbox build 1.0.2.1 image executed by PengVIn, so the same RVAs,
// byte checks and native handlers are used; calls go through
// host->memory.call_win64 (fault-guarded) and the two title functions x3GPS hooks
// are staged at boot with host->hooks.stage_entry.
#include "pengvin_mod.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <mutex>
#include <string>

#ifndef X3GPS_VERSION
#define X3GPS_VERSION "0.3.2"
#endif

namespace {

using std::uint8_t;
using std::uint16_t;
using std::uint32_t;
using std::uint64_t;
using std::int32_t;
using std::int64_t;
using std::uintptr_t;

// --- the title (build 1.0.2.1) ---
//
// The title's "start a route" (GPS manager, request): every route of every slot
// begins here. It frees the request's destination when done; kStartInnerRva is
// the part of it that does not.
constexpr uint32_t kImageSize = 0xB06D000; // SizeOfImage of the 1.0.2.1 title
constexpr uint32_t kStartRouteRva = 0x2A780B0;
constexpr uint8_t kStartRouteBytes[8] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xD6}; // push rsi; sub rsp,20h; mov rsi,rdx
constexpr uint32_t kStartInnerRva = 0x2A780E0;

// A route request, as far as this needs it.
constexpr std::size_t kRequestBytes = 0x58;
constexpr std::size_t kSlot = 0x00;        // i8: which route slot
constexpr std::size_t kShow = 0x01;        // two bytes, 1 and 1 for the waypoint: 0 here for trial routes
constexpr std::size_t kDestination = 0x48; // pointer to the destination object
// The search's rules, a word of flags read from the title's code: with kOneWay
// set a link is only taken in its own direction, and with kByDistance set the
// cost is metres, not seconds.
constexpr std::size_t kRules = 0x18;
constexpr std::size_t kKinds = 0x24;
constexpr uint32_t kOneWay = 1u << 1, kByDistance = 1u << 2;
constexpr uint32_t kHighway = 1u << 0;
// A destination that is a blip: class pointer, kind (4) at +8, the blip's handle at +0x10.
constexpr std::size_t kDestinationBytes = 0x18;
constexpr uint8_t kBlipKind = 4;
constexpr uint32_t kNativeLockRva = 0xAAD44E0;
constexpr uint32_t kLockEnterRva = 0x4B40;
constexpr uint32_t kLockLeaveRva = 0x4D9DAB0;

constexpr int kWaypointSlot = 0, kTrialSlot = 2;
constexpr uint32_t kHelperStyle = 0x1857A152; // "blip_style_objective", a style the game ships
constexpr float kRings[] = {14.0f, 28.0f};     // metres from the pin
constexpr int kDirections = 8;
constexpr int kTrials = kDirections * static_cast<int>(std::size(kRings));
constexpr float kEndSlack = 30.0f; // a trial route may end this much farther from the pin than the game's
constexpr float kMinGain = 60.0f;
constexpr float kMinGainShare = 0.10f;
constexpr float kTooShort = 150.0f;
constexpr float kClearGain = 0.25f;
constexpr uint64_t kTrialMs = 2500;

constexpr uint32_t joaat(const char* text)
{
    uint32_t h = 0;
    for (; *text; ++text) {
        h += static_cast<uint8_t>(*text);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}
constexpr uint32_t kHiddenModifier = joaat("blip_modifier_hidden");
static_assert(kHiddenModifier == 0xB946AEF0);

struct Point {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

constexpr uint32_t n_has = 0x03C0D490,          // PATH::_HAS_ROUTE_IN_GPS_SLOT
    n_pending = 0x03C0EE30,                    // PATH::_IS_PENDING_ROUTE_IN_GPS_SLOT
    n_length = 0x03C0C4B0,                     // PATH::_GET_ROUTE_LENGTH_IN_GPS_SLOT
    n_count = 0x03C0C0F0,                      // PATH::_GET_POINTS_COUNT_OF_ROUTE_IN_GPS_SLOT
    n_point = 0x03C0C090,                      // PATH::_GET_POINT_OF_ROUTE_IN_GPS_SLOT
    n_stop = 0x03C17590,                       // PATH::_STOP_ROUTE_IN_GPS_SLOT
    n_blip_coords = 0x044BE560,                // MAP::GET_BLIP_COORDS
    n_set_blip_coords = 0x044C28C0,            // MAP::SET_BLIP_COORDS
    n_add_blip = 0x044BBFE0,                   // MAP::BLIP_ADD_FOR_COORDS
    n_remove_blip = 0x044C2080,                // MAP::REMOVE_BLIP
    n_blip_scale = 0x044BCE30,                 // HUD::SET_BLIP_SCALE
    n_blip_modifier = 0x044BC2F0,              // MAP::BLIP_ADD_MODIFIER
    n_waypoint_active = 0x044C0DE0,            // MAP::IS_WAYPOINT_ACTIVE
    n_last_vehicle = 0x04501530,               // PLAYER::GET_PLAYERS_LAST_VEHICLE
    n_model = 0x03C0A460,                      // ENTITY::GET_ENTITY_MODEL
    n_is_bicycle = 0x04A89720,                 // VEHICLE::IS_THIS_MODEL_A_BICYCLE
    n_is_bike = 0x04A89780,                    // VEHICLE::IS_THIS_MODEL_A_BIKE
    n_top_speed = 0x04A866B0,                  // VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED
    n_player_ped = 0x04504480,                 // PLAYER::PLAYER_PED_ID
    n_in_vehicle = 0x04BF5E90;                // PED::IS_PED_IN_ANY_VEHICLE

// --- host, logging and small helpers ---

const pengvin_host_api_t* H = nullptr;
bool g_disabled = true;

pengvin_utf8_t utf8(const char* text) { return {reinterpret_cast<const uint8_t*>(text), std::strlen(text)}; }

void logf(const char* format, ...)
{
    if (!H)
        return;
    char text[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    H->log(H->ctx, PENGVIN_LOG_INFO, pengvin_utf8_t{reinterpret_cast<const uint8_t*>(text), std::strlen(text)});
}

uintptr_t base() { return H ? H->title_base : 0; }

uint64_t now_ms()
{
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}
int64_t clock_now()
{
    return static_cast<int64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}
constexpr double kClockUs = 1e-3; // one clock tick, in microseconds

bool mem_read(uintptr_t addr, void* out, std::size_t len)
{
    return H && addr && H->memory.read(addr, static_cast<uint8_t*>(out), len);
}
bool mem_write(uintptr_t addr, const void* data, std::size_t len)
{
    return H && addr && H->memory.write(addr, static_cast<const uint8_t*>(data), len);
}
template <typename T> bool rd(uintptr_t addr, T& value) { return mem_read(addr, &value, sizeof value); }
template <typename T> bool wr(uintptr_t addr, const T& value) { return mem_write(addr, &value, sizeof value); }

// --- settings (host-managed, live in Pause -> Settings -> PengVIn -> Mods) ---

struct ConfigIds {
    pengvin_config_id_t ignore_one_way = 0, best_side = 0, shortest_distance = 0;
    pengvin_config_id_t avoid_highways = 0;
    pengvin_config_id_t minimap_zoom = 0, minimap_zoom_driving = 0;
    pengvin_config_id_t arrows = 0, arrows_colour = 0, arrows_spacing = 0, arrows_distance = 0, arrows_pulse = 0;
} cfg;

pengvin_config_id_t g_open_action = 0;

bool cfg_bool(pengvin_config_id_t id, bool otherwise)
{
    return (H && id) ? H->config.get_bool(H->config.ctx, id) : otherwise;
}
int cfg_int(pengvin_config_id_t id, int otherwise)
{
    return (H && id) ? static_cast<int>(H->config.get_int(H->config.ctx, id)) : otherwise;
}
int cfg_choice(pengvin_config_id_t id, int otherwise)
{
    return (H && id) ? static_cast<int>(H->config.get_choice(H->config.ctx, id)) : otherwise;
}
void cfg_set_bool(pengvin_config_id_t id, bool value)
{
    if (H && id)
        H->config.set_bool(H->config.ctx, id, value);
}
void cfg_set_int(pengvin_config_id_t id, int value)
{
    if (H && id)
        H->config.set_int(H->config.ctx, id, value);
}
void cfg_set_choice(pengvin_config_id_t id, int index)
{
    if (H && id)
        H->config.set_choice(H->config.ctx, id, static_cast<uint32_t>(index));
}

std::atomic<bool> g_with_highways{false};
std::atomic<bool> g_small_bike{false};

// avoid_highways: 0 never, 1 on a bicycle or a scooter, 2 in every vehicle.
int avoid_highways()
{
    const int value = cfg_choice(cfg.avoid_highways, 1);
    return value < 0 || value > 2 ? 1 : value;
}

// The settings as bits: 1 best side, 2 wrong-way roads allowed, 4 shortest
// distance, 8 no highways (now, for the vehicle the player is in).
uint32_t settings()
{
    const int highways = avoid_highways();
    const bool avoid = highways == 2 || (highways == 1 && g_small_bike);
    return (cfg_bool(cfg.best_side, true) ? 1u : 0u) | (cfg_bool(cfg.ignore_one_way, true) ? 2u : 0u)
        | (cfg_bool(cfg.shortest_distance, false) ? 4u : 0u) | (avoid ? 8u : 0u);
}

// --- Win64 calls into the title ---

// Calls a Win64 function with up to 8 integer/pointer arguments (no XMM
// arguments; use a thunk below for the two icon functions that take a float).
bool win_call(uintptr_t func, std::initializer_list<uint64_t> args, uint64_t* out_rax = nullptr, uint32_t* out_sig = nullptr)
{
    uint64_t buf[8] = {};
    std::size_t n = 0;
    for (const uint64_t a : args) {
        if (n >= std::size(buf))
            break;
        buf[n++] = a;
    }
    uint64_t rax = 0;
    uint32_t sig = 0;
    const bool ok = H && H->memory.call_win64(func, buf, n, &rax, &sig);
    if (out_rax)
        *out_rax = rax;
    if (out_sig)
        *out_sig = sig;
    return ok;
}

// The native handlers' call context at rcx: argument cells, result cells, count.
struct Frame {
    uint64_t* args;
    uint64_t* returns;
    int32_t count;
    int32_t reserved;
};

// Calls a title native handler with a Frame in rcx. call_win64 catches a fault
// and PengVIn restores the title's script lock afterwards; the extra lock
// cleanup here mirrors the Windows mod for a host that does not.
bool native_call(uintptr_t handler, Frame* frame)
{
    if (!H || !handler)
        return false;
    const uint32_t tid = H->memory.win32_tid();
    uint32_t owner = 0, depth = 0;
    rd(base() + kNativeLockRva + 4, owner);
    const bool held = owner == tid;
    if (held)
        rd(base() + kNativeLockRva + 16, depth);
    uint64_t arg = reinterpret_cast<uint64_t>(frame);
    uint64_t rax = 0;
    uint32_t sig = 0;
    const bool ok = H->memory.call_win64(handler, &arg, 1, &rax, &sig);
    if (!ok && held) {
        for (int i = 0; i < 16; ++i) {
            uint32_t now_owner = 0, now_depth = 0;
            if (!rd(base() + kNativeLockRva + 4, now_owner) || now_owner != tid
                || !rd(base() + kNativeLockRva + 16, now_depth) || now_depth <= depth)
                break;
            const uint64_t lock = base() + kNativeLockRva;
            if (!win_call(base() + kLockLeaveRva, {lock}))
                break;
        }
    }
    return ok;
}

std::atomic<bool> g_dead{false}; // a native faulted: nothing more is called

// Handlers store vectors with aligned AVX moves, hence the alignment.
struct Call {
    alignas(32) uint64_t args[16] = {};
    alignas(32) uint64_t returns[16] = {};
    int count = 0;
    void push_u64(uint64_t v) { args[count++] = v; }
    void push_i32(int32_t v) { push_u64(static_cast<uint32_t>(v)); }
    void push_u32(uint32_t v) { push_u64(v); }
    void push_f32(float v) { push_u64(std::bit_cast<uint32_t>(v)); }
    void push_point(Point p)
    {
        push_u64(std::bit_cast<uint32_t>(p.x) | static_cast<uint64_t>(std::bit_cast<uint32_t>(p.y)) << 32);
        push_u64(std::bit_cast<uint32_t>(p.z));
    }
    bool run(uint32_t native)
    {
        if (g_dead)
            return false;
        Frame frame{args, returns, count, 0};
        if (native_call(base() + native, &frame))
            return true;
        g_dead = true;
        logf("the native at %x faulted: x3GPS is off until the game restarts", native);
        return false;
    }
};

bool slot_flag(uint32_t native, int slot)
{
    Call c;
    c.push_i32(slot);
    return c.run(native) && (c.returns[0] & 0xFF) != 0;
}

bool route_ready(int slot) { return slot_flag(n_has, slot) && !slot_flag(n_pending, slot); }

float route_length(int slot)
{
    Call c;
    c.push_i32(slot);
    return c.run(n_length) ? std::bit_cast<float>(static_cast<uint32_t>(c.returns[0])) : 0.0f;
}

bool route_end(int slot, Point& out)
{
    Call count;
    count.push_i32(slot);
    if (!count.run(n_count) || static_cast<int32_t>(count.returns[0]) < 1)
        return false;
    int last = static_cast<int32_t>(count.returns[0]) - 1;
    alignas(16) float at[4] = {};
    Call point;
    point.push_i32(slot);
    point.push_u64(reinterpret_cast<uint64_t>(&last));
    point.push_u64(reinterpret_cast<uint64_t>(at));
    if (!point.run(n_point) || !(point.returns[0] & 0xFF))
        return false;
    out = {at[0], at[1], at[2]};
    return true;
}

void stop_route(int slot)
{
    Call c;
    c.push_i32(slot);
    c.run(n_stop);
}

bool blip_coords(int32_t blip, Point& out)
{
    Call c;
    c.push_i32(blip);
    if (!c.run(n_blip_coords))
        return false;
    out = {std::bit_cast<float>(static_cast<uint32_t>(c.returns[0])),
           std::bit_cast<float>(static_cast<uint32_t>(c.returns[0] >> 32)),
           std::bit_cast<float>(static_cast<uint32_t>(c.returns[1]))};
    return true;
}

void move_blip(int32_t blip, Point to)
{
    Call c;
    c.push_i32(blip);
    c.push_point(to);
    c.run(n_set_blip_coords);
}

// --- route hooks and their shared state ---

std::mutex g_seen_lock;
struct Seen {
    uint8_t request[kRequestBytes];
    uint8_t destination[kDestinationBytes];
    uintptr_t manager;
    int32_t waypoint;
    bool fresh;
};
Seen g_seen{};
int32_t g_answer_for = 0, g_helper = 0;
int32_t g_rules_for = 0;
uint32_t g_game_rules = 0, g_game_kinds = 0;

void apply_rules(uint8_t* request)
{
    const uint32_t now = settings();
    uint32_t rules = 0;
    std::memcpy(&rules, request + kRules, 4);
    if (now & 2)
        rules &= ~kOneWay;
    if (now & 4)
        rules |= kByDistance;
    std::memcpy(request + kRules, &rules, 4);
    if ((now & 8) && !g_with_highways) {
        uint32_t kinds = 0;
        std::memcpy(&kinds, request + kKinds, 4);
        kinds &= ~kHighway;
        std::memcpy(request + kKinds, &kinds, 4);
    }
}

// Runs before the title's start_route(manager, request): the same work as the
// Windows mod's detour. rcx is the manager, rdx the request.
void start_route_before(uintptr_t, pengvin_regs_t* regs)
{
    if (!H || g_disabled || !regs)
        return;
    const uintptr_t request_ptr = static_cast<uintptr_t>(regs->rdx);
    const uintptr_t manager = static_cast<uintptr_t>(regs->rcx);
    if (!request_ptr)
        return;
    uint8_t request[kRequestBytes];
    if (!mem_read(request_ptr, request, sizeof request))
        return;
    const uint8_t slot = request[kSlot];
    if (slot == kWaypointSlot) {
        uint64_t destination_ptr = 0;
        std::memcpy(&destination_ptr, request + kDestination, 8);
        if (destination_ptr) {
            uint8_t destination[kDestinationBytes];
            if (mem_read(destination_ptr, destination, sizeof destination) && destination[8] == kBlipKind) {
                int32_t blip = 0;
                std::memcpy(&blip, destination + 0x10, 4);
                bool write_destination = false;
                {
                    std::lock_guard<std::mutex> lock(g_seen_lock);
                    if (blip != g_rules_for && blip != g_helper) {
                        g_rules_for = blip;
                        std::memcpy(&g_game_rules, request + kRules, 4);
                        std::memcpy(&g_game_kinds, request + kKinds, 4);
                    } else {
                        std::memcpy(request + kRules, &g_game_rules, 4);
                        uint32_t kinds = 0;
                        std::memcpy(&kinds, request + kKinds, 4);
                        kinds = (kinds & ~kHighway) | (g_game_kinds & kHighway);
                        std::memcpy(request + kKinds, &kinds, 4);
                    }
                    if (blip == g_answer_for && g_helper) {
                        // The game asks again for a pin already answered.
                        const int32_t helper = g_helper;
                        std::memcpy(destination + 0x10, &helper, 4);
                        write_destination = true;
                    } else if (blip != g_helper) {
                        std::memcpy(g_seen.request, request, kRequestBytes);
                        std::memcpy(g_seen.destination, destination, kDestinationBytes);
                        g_seen.manager = manager;
                        g_seen.waypoint = blip;
                        g_seen.fresh = true;
                    }
                }
                if (write_destination)
                    mem_write(destination_ptr + 0x10, destination + 0x10, 4);
            }
        }
        apply_rules(request);
        mem_write(request_ptr + kRules, request + kRules, 4);
        mem_write(request_ptr + kKinds, request + kKinds, 4);
    }
}

void drop_helper()
{
    int32_t blip = 0;
    {
        std::lock_guard<std::mutex> lock(g_seen_lock);
        blip = g_helper;
        g_helper = g_answer_for = 0;
    }
    if (!blip)
        return;
    Call c;
    c.push_u64(reinterpret_cast<uint64_t>(&blip)); // REMOVE_BLIP takes the variable and zeroes it
    c.run(n_remove_blip);
}

// Starts a route in `slot` to blip `to`, with the rules of the waypoint's own request.
void ask(const Seen& from, int slot, int32_t to)
{
    uint8_t request[kRequestBytes], destination[kDestinationBytes];
    std::memcpy(request, from.request, kRequestBytes);
    std::memcpy(destination, from.destination, kDestinationBytes);
    std::memcpy(destination + 0x10, &to, 4);
    request[kSlot] = static_cast<uint8_t>(slot);
    apply_rules(request);
    if (slot != kWaypointSlot)
        request[kShow] = request[kShow + 1] = 0;
    const uint8_t* at = destination;
    std::memcpy(request + kDestination, &at, 8);
    // As a native that starts a route does it: holding the natives' lock.
    const uint64_t lock = base() + kNativeLockRva;
    if (!win_call(base() + kLockEnterRva, {lock})) {
        logf("the route start's lock could not be taken");
        return;
    }
    uint32_t sig = 0;
    const bool ok = win_call(base() + kStartInnerRva,
                             {static_cast<uint64_t>(from.manager), reinterpret_cast<uint64_t>(request)}, nullptr, &sig);
    win_call(base() + kLockLeaveRva, {lock});
    if (!ok)
        logf("the route start's inner call faulted (signal %u)", sig);
}

enum class Phase { Idle, Baseline, Trial };
Phase g_phase = Phase::Idle;
Seen g_job{};
Point g_pin, g_best;
float g_game_length = 0.0f, g_game_end = 0.0f, g_best_length = 0.0f;
int g_trial = 0;
uint64_t g_trial_began = 0, g_trials_began = 0, g_settings_read = 0, g_asked = 0;
bool g_clear = false;
bool g_have_job = false;
uint32_t g_settings = ~0u;
uint32_t g_paused_plan = ~0u;

Point trial_point(int trial)
{
    const float ring = kRings[trial / kDirections];
    static constexpr int kOrder[kDirections] = {0, 4, 2, 6, 1, 5, 3, 7}; // opposite sides first
    const float angle = 6.2831853f * static_cast<float>(kOrder[trial % kDirections]) / kDirections;
    return {g_pin.x + ring * std::cos(angle), g_pin.y + ring * std::sin(angle), g_pin.z};
}

void begin_trial()
{
    stop_route(kTrialSlot);
    move_blip(g_helper, trial_point(g_trial));
    ask(g_job, kTrialSlot, g_helper);
    g_trial_began = now_ms();
}

void finish()
{
    stop_route(kTrialSlot);
    g_phase = Phase::Idle;
    const float gain = g_game_length - g_best_length;
    if (g_best_length <= 0.0f || gain < kMinGain || gain < g_game_length * kMinGainShare) {
        logf("kept the game's route, %.0f m (best other %.0f m, %.1f s)", g_game_length, g_best_length,
             (now_ms() - g_trials_began) / 1000.0);
        drop_helper();
        return;
    }
    move_blip(g_helper, g_best);
    {
        std::lock_guard<std::mutex> lock(g_seen_lock);
        g_answer_for = g_job.waypoint;
    }
    ask(g_job, kWaypointSlot, g_helper);
    logf("route %.0f m instead of %.0f m, aimed %.0f m from the pin (%.1f s)", g_best_length, g_game_length,
         std::hypot(g_best.x - g_pin.x, g_best.y - g_pin.y), (now_ms() - g_trials_began) / 1000.0);
}

void on_tick()
{
    const bool paused_plan = g_paused_plan != ~0u; // that plan was the route alone: do it over, with the better side
    g_paused_plan = ~0u;
    bool fresh = false;
    {
        std::lock_guard<std::mutex> lock(g_seen_lock);
        fresh = g_seen.fresh;
        if (fresh) {
            g_job = g_seen;
            g_seen.fresh = false;
        }
    }
    if (fresh) { // a new pin: whatever was going on is for the old one
        if (g_phase == Phase::Trial)
            stop_route(kTrialSlot);
        drop_helper();
        g_phase = Phase::Baseline;
        g_have_job = true;
        g_with_highways = false;
        g_asked = now_ms();
        logf("waypoint %x", g_job.waypoint);
        return;
    }

    bool changed = false;
    if (const uint64_t at = now_ms(); at - g_settings_read >= 500) { // twice a second
        g_settings_read = at;
        const uint32_t now = settings();
        changed = now != g_settings && g_settings != ~0u;
        if (now != g_settings)
            logf("settings: best side %s, wrong-way roads %s, %s, highways %s", now & 1 ? "on" : "off", now & 2 ? "on" : "off",
                 now & 4 ? "shortest" : "quickest", now & 8 ? "avoided" : "allowed");
        g_settings = now;
    }
    changed = changed || paused_plan;
    if (g_phase == Phase::Idle && !g_helper && !(changed && g_have_job))
        return;

    Call active;
    if (!active.run(n_waypoint_active) || !(active.returns[0] & 0xFF)) { // the pin is gone
        if (g_phase == Phase::Trial)
            stop_route(kTrialSlot);
        drop_helper();
        g_phase = Phase::Idle;
        g_have_job = false;
        return;
    }
    if (changed) { // plan the pin's route again under the new settings
        if (g_phase == Phase::Trial)
            stop_route(kTrialSlot);
        drop_helper();
        g_with_highways = false;
        g_asked = now_ms();
        ask(g_job, kWaypointSlot, g_job.waypoint);
        g_phase = Phase::Baseline;
        logf("planning again");
        return;
    }

    if (g_phase == Phase::Baseline) { // no route is planned on foot: this waits for as long as it takes
        if (!route_ready(kWaypointSlot)) {
            // On foot the slot stays pending. Not pending and no route: there is none off the highways.
            if ((g_settings & 8) && !g_with_highways && now_ms() - g_asked > 1500 && !slot_flag(n_has, kWaypointSlot)
                && !slot_flag(n_pending, kWaypointSlot)) {
                g_with_highways = true;
                g_asked = now_ms();
                ask(g_job, kWaypointSlot, g_job.waypoint);
                logf("no route off the highways: planning with them");
            }
            return;
        }
        g_game_length = route_length(kWaypointSlot);
        g_phase = Phase::Idle;
        logf("route %.0f m", g_game_length);
        if (!(settings() & 1))
            return;
        Point game_end;
        if (g_game_length < kTooShort || !blip_coords(g_job.waypoint, g_pin) || !route_end(kWaypointSlot, game_end))
            return;
        g_game_end = std::hypot(game_end.x - g_pin.x, game_end.y - g_pin.y);
        Call add;
        add.push_u32(kHelperStyle);
        add.push_point(g_pin);
        const int32_t helper = add.run(n_add_blip) ? static_cast<int32_t>(add.returns[0]) : 0;
        if (!helper) {
            logf("no helper blip");
            return;
        }
        {
            std::lock_guard<std::mutex> lock(g_seen_lock);
            g_helper = helper;
        }
        Call hide; // the helper is ours, not the player's: hidden, and no size in case it is not
        hide.push_i32(helper);
        hide.push_u32(kHiddenModifier);
        if (!hide.run(n_blip_modifier) || !(hide.returns[0] & 0xFF))
            logf("the helper blip did not take the hidden modifier");
        Call shrink;
        shrink.push_i32(helper);
        shrink.push_f32(0.0f);
        shrink.run(n_blip_scale);
        g_best_length = 0.0f;
        g_trial = 0;
        g_clear = false;
        g_trials_began = now_ms();
        g_phase = Phase::Trial;
        begin_trial();
    } else if (g_phase == Phase::Trial) {
        const bool ready = route_ready(kTrialSlot);
        if (!ready && now_ms() - g_trial_began < kTrialMs)
            return;
        Point end;
        if (ready && route_end(kTrialSlot, end) && std::hypot(end.x - g_pin.x, end.y - g_pin.y) <= g_game_end + kEndSlack) {
            const float length = route_length(kTrialSlot);
            if (length > 0.0f && (g_best_length <= 0.0f || length < g_best_length)) {
                g_best_length = length;
                g_best = trial_point(g_trial);
                g_clear = length < g_game_length * (1.0f - kClearGain);
            }
        }
        // Done early when a trial was clearly the better side, or the near ring found a gain at all.
        const bool gain = g_best_length > 0.0f && g_game_length - g_best_length >= kMinGain
            && g_game_length - g_best_length >= g_game_length * kMinGainShare;
        if (++g_trial < kTrials && !g_clear && !(gain && g_trial % kDirections == 0))
            begin_trial();
        else
            finish();
    }
}

// While the game is paused no script runs, so no script tick comes. This runs
// from the game's frame function: twice a second, when the settings are not the
// ones the route was last planned for, plan the pin's route again.
void paused_tick()
{
    static uint64_t read = 0;
    const uint64_t at = now_ms();
    if (at - read < 500)
        return;
    read = at;
    const uint32_t now = settings();
    if (g_settings == ~0u) { // no script tick yet: these are the settings the game planned with
        g_settings = now;
        return;
    }
    if (now == (g_paused_plan != ~0u ? g_paused_plan : g_settings))
        return;
    Seen pin{};
    {
        std::lock_guard<std::mutex> lock(g_seen_lock);
        pin = g_seen; // the pin may have been set on this very map
    }
    Call active;
    if (!pin.manager || !active.run(n_waypoint_active) || !(active.returns[0] & 0xFF))
        return;
    g_paused_plan = now;
    ask(pin, kWaypointSlot, pin.waypoint);
    logf("settings changed with no script tick (the game paused, or no tick yet): planning again");
}

// Twice a second: whether the player's vehicle is a bicycle or a scooter.
constexpr float kScooterSpeed = 30.0f;
void small_bike()
{
    static uint64_t read = 0, model_was = 0;
    const uint64_t at = now_ms();
    if (at - read < 500 || avoid_highways() != 1)
        return;
    read = at;
    Call vehicle, model;
    if (!vehicle.run(n_last_vehicle) || !(vehicle.returns[0] | vehicle.returns[1]))
        return;
    model.push_u64(vehicle.returns[0]); // an entity handle is two cells
    model.push_u64(vehicle.returns[1]);
    if (!model.run(n_model) || model.returns[0] == model_was)
        return;
    model_was = model.returns[0];
    Call bicycle, bike, speed;
    bicycle.push_u64(model_was);
    bike.push_u64(model_was);
    speed.push_u64(vehicle.returns[0]);
    speed.push_u64(vehicle.returns[1]);
    const bool is_bicycle = bicycle.run(n_is_bicycle) && (bicycle.returns[0] & 0xFF);
    const bool is_bike = bike.run(n_is_bike) && (bike.returns[0] & 0xFF);
    const float top = speed.run(n_top_speed) ? std::bit_cast<float>(static_cast<uint32_t>(speed.returns[0])) : 0.0f;
    g_small_bike = is_bicycle || (is_bike && top > 0.0f && top < kScooterSpeed);
    logf("vehicle %llx: %s, top speed %.1f m/s: %s", static_cast<unsigned long long>(model_was),
         is_bicycle ? "a bicycle" : is_bike ? "a motorbike" : "not a bike", top, g_small_bike ? "kept off highways" : "highways allowed");
}

// --- the minimap's zoom ---
//
// The minimap manager (a global pointer) points at the radar config in use at
// +0x498: a row of floats behind a name hash, of which the first is the zoom,
// larger being closer. The zoom is that float times the setting, put back when
// the setting goes or the game changes config.
constexpr uint32_t kMinimapManagerRva = 0x74FC260;
constexpr std::size_t kRadarConfig = 0x498;
uintptr_t g_zoom_at = 0; // the float that is changed now
float g_zoom_was = 0.0f, g_zoom_put = 0.0f;
int g_zoom_percent = 100;
uint64_t g_zoom_read = 0;

bool zoom(int percent)
{
    uintptr_t manager = 0;
    if (!rd(base() + kMinimapManagerRva, manager)) {
        g_zoom_at = 0;
        return false;
    }
    uintptr_t now = 0;
    if (manager && !rd(manager + kRadarConfig, now))
        now = 0;
    if (g_zoom_at && (g_zoom_at != now || percent != g_zoom_percent)) {
        float held = 0.0f;
        if (rd(g_zoom_at, held) && held == g_zoom_put) // else the game wrote it since: leave its value
            wr(g_zoom_at, g_zoom_was);
        g_zoom_at = 0;
    }
    if (now && !g_zoom_at && percent != 100) {
        float held = 0.0f;
        if (rd(now, held) && held > 0.01f && held < 1000.0f) {
            g_zoom_was = held;
            g_zoom_put = held * static_cast<float>(percent) / 100.0f;
            if (wr(now, g_zoom_put))
                g_zoom_at = now;
        }
    }
    g_zoom_percent = percent;
    return true;
}

// Five times a second: the zoom for on foot or for driving, in percent of the game's own.
void minimap()
{
    const uint64_t at = now_ms();
    if (at - g_zoom_read < 200)
        return;
    g_zoom_read = at;
    auto setting = [](pengvin_config_id_t id) {
        const int percent = cfg_int(id, 100);
        return percent < 20 || percent > 500 ? 100 : percent;
    };
    const int foot = setting(cfg.minimap_zoom), driving = setting(cfg.minimap_zoom_driving);
    int want = foot;
    if (foot != driving) {
        Call me;
        if (!me.run(n_player_ped) || !(me.returns[0] | me.returns[1]))
            return; // no player yet
        Call in;
        in.push_u64(me.returns[0]); // an entity handle is two cells
        in.push_u64(me.returns[1]);
        in.push_u64(0);
        in.push_u64(0);
        in.push_u64(0);
        if (in.run(n_in_vehicle) && (in.returns[0] & 0xFF))
            want = driving;
    }
    if (want != g_zoom_percent)
        logf("minimap zoom %d %%", want);
    if (!zoom(want))
        logf("the minimap's config was not there to change");
}

// --- route arrows: the game's own race chevrons along the waypoint's route ---
//
// How the game's icons work is from Route Arrows by SpysyWeeb (MIT); the code
// is x3GPS's own. This is a direct port of src/arrows.inc.

constexpr uint32_t kGpsPtrRva = 0x7BC7E88, kGpsManagerRva = 0x7457D40;
constexpr std::size_t kGpsSlots = 0x30, kGpsCount = 0x10, kGpsPoints = 0xA0;
constexpr int32_t kGpsMost = 2559;

constexpr uint32_t kIconSlotsRva = 0x914B7E0, kIconFreeRva = 0x914B3D0, kIconsInUseRva = 0x914B5D8;
constexpr int kIconSlots = 128, kIconSpare = 32;
constexpr std::size_t kIconSlot = 0x150, kIconPlace = 0x120;
constexpr uint32_t kIconCreateRva = 0x39F9760, // int (const IconDesc*): the slot, or -1
    kIconNumberRva = 0x39F9E60,                // void (int slot, float size, int part)
    kIconStateRva = 0x39F4780,                 // void (int slot, const IconStates*)
    kIconRemoveRva = 0x39F4620,                // void (int slot, bool later, u32 exit state, bool free the slot)
    kIconFadeRva = 0x39FA040;                  // void (int slot, float strength)
struct IconSig {
    uint32_t rva;
    uint8_t bytes[7];
};
constexpr IconSig kIconSigs[] = {
    {0x39F9786, {0x48, 0x8D, 0x0D, 0x63, 0x70, 0x76, 0x05}}, {0x39F9E78, {0x48, 0x8D, 0x0D, 0x71, 0x69, 0x76, 0x05}},
    {0x39F4792, {0x48, 0x8D, 0x0D, 0x57, 0xC0, 0x76, 0x05}}, {0x39F4630, {0x48, 0x8D, 0x0D, 0xB9, 0xC1, 0x76, 0x05}},
    {0x39FA04D, {0x48, 0x8D, 0x0D, 0x9C, 0x67, 0x76, 0x05}},
};
constexpr uint32_t kRaceChevron = 0xC7928B7E;
constexpr uint32_t kOurChevron = 0x6538C6CC;
constexpr uint32_t kStateShown = 0xB68B7FF0, kStatePulse = 0x622421C8;
struct IconDesc { // what create reads: the model's x (the way it points), y (up from the road), z (its width), its place
    uint32_t kind, pad[3];
    float x[4], y[4], z[4], at[4];
};
static_assert(sizeof(IconDesc) == 0x50);
struct IconStates {
    uint32_t room, count;
    const uint32_t* names;
    uint8_t flag;
};

constexpr uint32_t kIconKindsRva = 0x914B398, kIconKindCountRva = 0x914B3A0;
constexpr int kNameSpots = 12, kKickSpots = 2;
constexpr uint32_t kKickGame = 0x3E800000, kKickNone = 0;
constexpr uint32_t kArrowColours[][3] = {
    {0x2799C363, 0xEC43F4EE, 0x9F9CF4D7}, // Route: the minimap line's
    {0x067FA8F3, 0x067FA8F3, 0x067FA8F3}, // White
    {0x95D04BEA, 0xD41CAB1D, 0xD41CAB1D}, // Yellow
    {0x598C0DF7, 0x18343FD7, 0x18343FD7}, // Orange
    {0x780B9EBB, 0xD85DC4C1, 0xD85DC4C1}, // Red
    {0xD19F3DF6, 0x06F77286, 0x06F77286}, // Pink
    {0x50EEBE42, 0x0CDCE4D3, 0x0CDCE4D3}, // Purple
    {0x2601BEE4, 0x618870FF, 0x618870FF}, // Blue
    {0xFD7C0139, 0x1D1F793F, 0x1D1F793F}, // Green
    {0x291B1928, 0x561646E4, 0x7B587834}, // Race pink: the game's own
};
constexpr int kArrowColourCount = static_cast<int>(std::size(kArrowColours));
constexpr uint8_t kNamePlaces[kNameSpots] = {1, 0, 1, 0, 0, 2, 1, 0, 0, 0, 1, 0};

constexpr uint32_t n_coords = 0x03C09D00, // ENTITY::GET_ENTITY_COORDS
    n_ground = 0x03E85910;                // MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD

constexpr int kArrowMost = 67;
constexpr int kLineMost = 384;
constexpr int kLayPerTick = 4;
constexpr float kArrowSize = 2.0f;
constexpr float kHalfThick = 0.043f;
constexpr float kFirst = 8.0f;
constexpr float kGone = 3.0f;
constexpr float kFadeOver = 8.0f;
constexpr float kOffLine = 0.75f;
constexpr float kSmooth = 5.0f;
constexpr float kProbeAbove = 2.0f, kGroundWithin = 3.0f;
constexpr float kNoGroundLift = 0.2f;
constexpr int kFull = 8;
constexpr uint64_t kStoppedMs = 10000;

struct ArrowSet {
    bool on = true, pulse = true;
    int colour = 7, spacing = 5, reach = 200;
};
struct Arrow {
    int slot = -1;
    float at[3]{};
    Point anchor;
    Point pos;
    float dx = 0.0f, dy = 0.0f;
    float ahead = 0.0f;
    bool grounded = false;
    uint8_t phase = 0, shown = 0;
};
struct Want {
    Point anchor, pos;
    float dx, dy, ahead;
};

ArrowSet g_set;
Arrow g_arrows[kArrowMost];
Want g_wants[kArrowMost];
int g_want_n = 0, g_want_next = 0;
Point g_line[kLineMost];
float g_line_at[kLineMost];
int g_line_n = 0;
bool g_arrows_dead = false, g_arrows_live = false, g_driving = false, g_route = false, g_pending = false;
int g_colour = -2;
uintptr_t g_names[kNameSpots] = {};
uintptr_t g_kicks[kKickSpots] = {};
uint32_t g_names_was[kNameSpots] = {};
uintptr_t g_thunk_number = 0, g_thunk_fade = 0;
int g_strength = 0, g_target = 0, g_serial = 0, g_reground = 0, g_arrows_out = 0;
uint64_t g_set_read = 0, g_looked = 0, g_state_read = 0, g_layout_at = 0, g_still_since = 0, g_pulse_step = 0,
         g_reground_at = 0;
Point g_layout_car, g_still_at;

float flat(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

// Natives new to x3GPS with the arrows: one that faults ends the arrows, not the routing.
bool arrow_native(uint32_t native, Call& c)
{
    Frame frame{c.args, c.returns, c.count, 0};
    if (native_call(base() + native, &frame))
        return true;
    g_arrows_dead = true;
    logf("arrows: the native at %x faulted: no arrows until the game restarts", native);
    return false;
}

bool icon_call(uintptr_t func, std::initializer_list<uint64_t> args, uint64_t* out_rax = nullptr)
{
    uint32_t sig = 0;
    if (win_call(func, args, out_rax, &sig))
        return true;
    g_arrows_dead = true;
    logf("arrows: the game's icon call at %llx faulted: no arrows until the game restarts",
         static_cast<unsigned long long>(func - base()));
    return false;
}

uintptr_t icon_slot(int slot) { return base() + kIconSlotsRva + static_cast<uintptr_t>(slot) * kIconSlot; }

// --- the route's line ---

bool read_line(float reach)
{
    g_line_n = 0;
    uintptr_t manager = 0;
    if (!rd(base() + kGpsPtrRva, manager) || manager != base() + kGpsManagerRva)
        return false;
    uintptr_t slot = 0;
    if (!rd(manager + kGpsSlots, slot) || !slot)
        return false;
    int32_t count = 0;
    if (!rd(slot + kGpsCount, count) || count < 2 || count > kGpsMost)
        return false;
    const int total = std::min<int>(count, kLineMost);
    alignas(16) float points[kLineMost * 4];
    if (!mem_read(slot + kGpsPoints, points, static_cast<std::size_t>(total) * 16))
        return false;
    for (int i = 0; i < total; ++i) {
        const Point p{points[i * 4], points[i * 4 + 1], points[i * 4 + 2]};
        if (!(std::fabs(p.x) < 1e5f && std::fabs(p.y) < 1e5f && std::fabs(p.z) < 1e4f))
            return false; // the game is writing it
        g_line[i] = p;
        g_line_at[i] = i ? g_line_at[i - 1] + std::hypot(p.x - g_line[i - 1].x, p.y - g_line[i - 1].y, p.z - g_line[i - 1].z) : 0.0f;
        g_line_n = i + 1;
        if (g_line_at[i] > reach)
            break;
    }
    return g_line_n >= 2;
}

Point line_point(float s)
{
    float* end = g_line_at + g_line_n;
    const float* next = std::upper_bound(g_line_at + 1, end - 1, s);
    const int i = static_cast<int>(next - g_line_at) - 1;
    const float length = g_line_at[i + 1] - g_line_at[i];
    float t = length > 0.001f ? (s - g_line_at[i]) / length : 0.0f;
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    const Point a = g_line[i], b = g_line[i + 1];
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

float along_line(Point q, float least, float most, float& off)
{
    float best = 1e18f, at = least;
    float* end = g_line_at + g_line_n;
    int i = static_cast<int>(std::lower_bound(g_line_at + 1, end, least) - g_line_at) - 1;
    for (; i + 1 < g_line_n && g_line_at[i] <= most; ++i) {
        const Point a = g_line[i], b = g_line[i + 1];
        const float ex = b.x - a.x, ey = b.y - a.y, len2 = ex * ex + ey * ey;
        float t = len2 > 1e-6f ? ((q.x - a.x) * ex + (q.y - a.y) * ey) / len2 : 0.0f;
        t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
        const float px = a.x + ex * t - q.x, py = a.y + ey * t - q.y, d2 = px * px + py * py;
        if (d2 < best && std::fabs(a.z + (b.z - a.z) * t - q.z) < 4.0f) {
            best = d2;
            at = g_line_at[i] + (g_line_at[i + 1] - g_line_at[i]) * t;
        }
    }
    off = std::sqrt(best);
    return at;
}

// --- the game's icons ---

// The slot still holds the icon we made. The game empties its icons at a new
// session and gives the slots to its own, which must not be touched.
bool ours(const Arrow& a)
{
    if (a.slot < 0 || a.slot >= kIconSlots)
        return false;
    uintptr_t held_ptr = 0;
    if (!rd(icon_slot(a.slot), held_ptr) || !held_ptr)
        return false;
    float held[3] = {};
    if (!mem_read(icon_slot(a.slot) + kIconPlace, held, sizeof held))
        return false;
    return std::fabs(held[0] - a.at[0]) < 0.01f && std::fabs(held[1] - a.at[1]) < 0.01f && std::fabs(held[2] - a.at[2]) < 0.01f;
}

void take(Arrow& a)
{
    if (a.slot < 0)
        return;
    if (ours(a))
        icon_call(base() + kIconRemoveRva, {static_cast<uint64_t>(static_cast<uint32_t>(a.slot)), 0, 0, 1});
    a.slot = -1;
    --g_arrows_out;
}

void clear_arrows()
{
    for (Arrow& a : g_arrows)
        take(a);
    g_want_n = g_want_next = 0;
}

// The road under `p`: its height, and how much it rises per metre along (dx, dy) and to the right of it.
bool ground_under(Point p, float dx, float dy, float& z, float& along, float& across)
{
    alignas(16) float found[4] = {};
    alignas(16) float normal[8] = {};
    Call c;
    c.push_point({p.x, p.y, p.z + kProbeAbove});
    c.push_u64(reinterpret_cast<uint64_t>(found));
    c.push_u64(reinterpret_cast<uint64_t>(normal));
    if (!arrow_native(n_ground, c) || !(c.returns[0] & 0xFF) || !std::isfinite(found[0]) || std::fabs(found[0] - p.z) > kGroundWithin)
        return false;
    z = found[0];
    const float nx = normal[0], ny = normal[1], nz = normal[2], length = std::hypot(nx, ny, nz);
    if (std::isfinite(length) && std::fabs(length - 1.0f) <= 0.05f && nz >= 0.5f) { // else no road's normal: level
        along = -(nx * dx + ny * dy) / nz;
        across = -(nx * dy - ny * dx) / nz;
    }
    return true;
}

// Makes the chevron of `a` from its pos and direction. False when the game has none to spare.
bool lay(Arrow& a)
{
    uint32_t free_slots = 0, in_use = 0;
    if (!rd(base() + kIconFreeRva, free_slots) || !rd(base() + kIconsInUseRva, in_use)
        || free_slots >= static_cast<uint32_t>(kIconSlots) || in_use >= static_cast<uint32_t>(kIconSlots - kIconSpare))
        return false;
    float z = a.pos.z + kNoGroundLift, along = 0.0f, across = 0.0f;
    a.grounded = ground_under(a.pos, a.dx, a.dy, z, along, across);
    if (g_arrows_dead)
        return false;
    // No road is steeper than 25 degrees, or rolls more than 12: more is a kerb's or a barrier's face.
    along = along < -0.466f ? -0.466f : along > 0.466f ? 0.466f : along;
    across = across < -0.213f ? -0.213f : across > 0.213f ? 0.213f : across;
    const float c = 1.0f / std::sqrt(1.0f + along * along), l = 1.0f / std::sqrt(1.0f + along * along + across * across);
    alignas(16) IconDesc d{};
    d.kind = kOurChevron;
    d.x[0] = a.dx * c, d.x[1] = a.dy * c, d.x[2] = along * c; // along the road
    d.y[0] = (-a.dx * along - a.dy * across) * l, d.y[1] = (a.dx * across - a.dy * along) * l, d.y[2] = l; // the road's normal
    d.z[0] = d.x[1] * d.y[2] - d.x[2] * d.y[1], d.z[1] = d.x[2] * d.y[0] - d.x[0] * d.y[2], d.z[2] = d.x[0] * d.y[1] - d.x[1] * d.y[0];
    d.at[0] = d.at[3] = a.pos.x; // the game's own requests repeat x in the fourth place
    d.at[1] = a.pos.y;
    d.at[2] = z + 0.03f + kHalfThick * kArrowSize / l; // its underside just clear of the road
    uint64_t rax = 0;
    if (!icon_call(base() + kIconCreateRva, {reinterpret_cast<uint64_t>(&d)}, &rax))
        return false;
    const int slot = static_cast<int>(static_cast<int32_t>(rax));
    if (slot < 0 || slot >= kIconSlots)
        return false;
    const uint32_t state = kStateShown;
    const IconStates list{1, 1, &state, 0};
    if (!icon_call(base() + kIconStateRva, {static_cast<uint64_t>(static_cast<uint32_t>(slot)), reinterpret_cast<uint64_t>(&list)}))
        return false;
    if (!g_thunk_number
        || !icon_call(g_thunk_number, {static_cast<uint64_t>(static_cast<uint32_t>(slot)), 0, std::bit_cast<uint32_t>(kArrowSize)}))
        return false;
    a.slot = slot;
    a.at[0] = d.at[0], a.at[1] = d.at[1], a.at[2] = d.at[2];
    a.shown = kFull;
    ++g_arrows_out;
    return true;
}

// --- the colour ---

bool kind_spots(uint32_t kind, uintptr_t* names, uintptr_t* kicks)
{
    uintptr_t table = 0;
    uint16_t kinds = 0;
    if (!rd(base() + kIconKindsRva, table) || !rd(base() + kIconKindCountRva, kinds))
        return false;
    uintptr_t def = 0;
    for (int i = 0; table && kinds <= 64 && i < kinds && !def; ++i) {
        uint32_t name = 0;
        if (!rd(table + static_cast<uintptr_t>(i) * 0x10, name))
            return false;
        if (name == kind) {
            if (!rd(table + static_cast<uintptr_t>(i) * 0x10 + 8, def))
                return false;
        }
    }
    uint32_t part_count = 0;
    if (!def || !rd(def + 0xC, part_count) || part_count != 1)
        return false;
    uintptr_t parts = 0, part = 0;
    if (!rd(def + 0x10, parts) || !parts || !rd(parts, part) || !part)
        return false;
    uintptr_t states = 0;
    uint16_t state_count = 0;
    if (!rd(part + 0x48, states) || !states || !rd(part + 0x50, state_count) || state_count > 16)
        return false;
    int n = 0, k = 0;
    for (int s = 0; s < state_count; ++s) {
        uintptr_t tracks = 0;
        if (!rd(states + static_cast<uintptr_t>(s) * 0x10 + 8, tracks) || !tracks)
            return false;
        for (const int track : {0, 5, 6}) {
            uint32_t keys = 0;
            uintptr_t key = 0;
            if (!rd(tracks + static_cast<uintptr_t>(track) * 0x10 + 4, keys)
                || !rd(tracks + static_cast<uintptr_t>(track) * 0x10 + 8, key) || keys > 8 || (keys && !key))
                return false;
            for (uint32_t i = 0; i < keys; ++i, key += 0x18) {
                if (track ? n + 2 > kNameSpots : k + 1 > kKickSpots)
                    return false;
                if (track) {
                    names[n++] = key + 0x10;
                    names[n++] = key + 0x14;
                } else {
                    kicks[k++] = key + 0x10;
                }
            }
        }
    }
    return n == kNameSpots && k == kKickSpots;
}

// Our chevron kind in colour `to`, or as the game made it (-1). Memory only: the game looks each
// name up when it uses it.
void colour(int to)
{
    if (g_colour == -2) { // find the kind's data once, and keep what the game had there
        uintptr_t race_names[kNameSpots] = {};
        uintptr_t race_kicks[kKickSpots] = {};
        bool good = kind_spots(kOurChevron, g_names, g_kicks) && kind_spots(kRaceChevron, race_names, race_kicks);
        for (int i = 0; good && i < kNameSpots; ++i)
            good = std::find(std::begin(race_names), std::end(race_names), g_names[i]) == std::end(race_names);
        for (int i = 0; good && i < kKickSpots; ++i) {
            uint32_t kick = 0;
            if (!rd(g_kicks[i], kick) || !(kick == kKickGame || kick == kKickNone) || g_kicks[i] == race_kicks[0]
                || g_kicks[i] == race_kicks[1])
                good = false;
        }
        if (!good) {
            logf("arrows: the chevron's colour data is not as expected: they stay the game's pink");
            g_names[0] = 0;
        } else {
            for (int i = 0; i < kNameSpots; ++i)
                if (!rd(g_names[i], g_names_was[i]))
                    good = false;
            if (!good) {
                logf("arrows: the chevron's colour data could not be read: they stay the game's pink");
                g_names[0] = 0;
            }
        }
    }
    g_colour = to;
    if (!g_names[0])
        return;
    for (int i = 0; i < kNameSpots; ++i) {
        const uint32_t value = to < 0 ? g_names_was[i] : kArrowColours[to][kNamePlaces[i]];
        wr(g_names[i], value);
    }
    for (const uintptr_t kick : g_kicks) {
        const uint32_t value = to < 0 ? kKickGame : kKickNone;
        wr(kick, value);
    }
}

// --- each tick ---

bool arrow_settings(uint64_t now)
{
    if (g_set_read && now - g_set_read < 500)
        return false;
    g_set_read = now ? now : 1;
    auto number = [](pengvin_config_id_t id, int otherwise, int least, int most) {
        const int value = cfg_int(id, otherwise);
        return value < least || value > most ? otherwise : value;
    };
    ArrowSet now_set;
    now_set.on = cfg_bool(cfg.arrows, true);
    now_set.pulse = cfg_bool(cfg.arrows_pulse, true);
    now_set.colour = number(cfg.arrows_colour, 7, 0, kArrowColourCount - 1);
    now_set.spacing = number(cfg.arrows_spacing, 5, 3, 10);
    now_set.reach = number(cfg.arrows_distance, 200, 50, 600);
    if (now_set.reach > (kArrowMost - 3) * now_set.spacing)
        now_set.reach = (kArrowMost - 3) * now_set.spacing; // as far as the game's icons go
    const bool changed = now_set.spacing != g_set.spacing || now_set.reach != g_set.reach; // what lays them afresh
    g_set = now_set;
    return changed;
}

void layout(Point car)
{
    const float spacing = static_cast<float>(g_set.spacing), reach = static_cast<float>(g_set.reach);
    if (!read_line(reach + 120.0f))
        return; // no route to read just now: the arrows stay
    float off = 0.0f, base = -1.0f, nearest = 1e9f;
    const float here = along_line(car, 0.0f, 80.0f, off);
    for (Arrow& a : g_arrows) {
        if (a.slot < 0)
            continue;
        const float s = along_line(a.anchor, here + a.ahead - 30.0f, here + a.ahead + 10.0f, off);
        a.ahead = s - here;
        if (off > kOffLine || a.ahead < kGone || a.ahead > reach + spacing * 0.5f) {
            take(a);
        } else if (a.ahead < nearest) {
            nearest = a.ahead;
            base = s;
        }
    }
    // Places a spacing apart, in step with the arrows that lie: those with no arrow yet are wanted.
    const float first = here + kFirst, last = here + reach < g_line_at[g_line_n - 1] ? here + reach : g_line_at[g_line_n - 1];
    float s = base < 0.0f ? first : base - std::floor((base - first) / spacing) * spacing;
    g_want_n = g_want_next = 0;
    for (; s <= last && g_want_n < kArrowMost; s += spacing) {
        bool taken = false;
        for (const Arrow& a : g_arrows)
            taken = taken || (a.slot >= 0 && std::fabs(here + a.ahead - s) < spacing * 0.5f);
        if (taken)
            continue;
        const Point before = line_point(s - kSmooth), on = line_point(s), after = line_point(s + kSmooth);
        const float dx = after.x - before.x, dy = after.y - before.y, length = std::hypot(dx, dy);
        if (length < 0.01f)
            continue;
        g_wants[g_want_n++] = {on,
                               {(before.x + 2.0f * on.x + after.x) / 4.0f, (before.y + 2.0f * on.y + after.y) / 4.0f,
                                (before.z + 2.0f * on.z + after.z) / 4.0f},
                               dx / length, dy / length, s - here};
    }
    // An arrow laid where the road had not loaded yet is laid again once it has: two looked at, four times a second.
    if (const uint64_t now = now_ms(); now - g_reground_at >= 250) {
        g_reground_at = now;
        for (int tried = 0, i = 0; i < kArrowMost && tried < 2 && !g_arrows_dead; ++i) {
            Arrow& a = g_arrows[g_reground = (g_reground + 1) % kArrowMost];
            if (a.slot < 0 || a.grounded)
                continue;
            ++tried;
            float z = 0.0f, along = 0.0f, across = 0.0f;
            if (!ground_under(a.pos, a.dx, a.dy, z, along, across))
                continue;
            take(a);
            lay(a);
        }
    }
}

void look(uint64_t now)
{
    Call me;
    if (!me.run(n_player_ped) || !(me.returns[0] | me.returns[1])) {
        g_target = 0;
        return;
    }
    if (now - g_state_read >= 250) {
        g_state_read = now;
        Call in;
        in.push_u64(me.returns[0]); // an entity handle is two cells
        in.push_u64(me.returns[1]);
        in.push_u64(0);
        in.push_u64(0);
        in.push_u64(0);
        g_driving = in.run(n_in_vehicle) && (in.returns[0] & 0xFF);
        g_route = slot_flag(n_has, kWaypointSlot);
        g_pending = slot_flag(n_pending, kWaypointSlot);
    }
    if (!g_driving || !g_route) {
        g_target = 0;
        return;
    }
    Call where;
    where.push_u64(me.returns[0]);
    where.push_u64(me.returns[1]);
    where.push_u64(0);
    if (!arrow_native(n_coords, where))
        return;
    const Point car{std::bit_cast<float>(static_cast<uint32_t>(where.returns[0])),
                    std::bit_cast<float>(static_cast<uint32_t>(where.returns[0] >> 32)),
                    std::bit_cast<float>(static_cast<uint32_t>(where.returns[1]))};
    if (!(std::fabs(car.x) < 1e5f && std::fabs(car.y) < 1e5f))
        return;
    if (flat(car, g_still_at) > 1.0f) {
        g_still_at = car;
        g_still_since = now;
    }
    g_target = now - g_still_since < kStoppedMs ? kFull : 0; // stood still: they fade out
    if (!g_target || g_pending)
        return; // while the game plans, the arrows stay as they are
    if (flat(car, g_layout_car) < 0.5f && now - g_layout_at < 500)
        return;
    g_layout_car = car;
    g_layout_at = now;
    layout(car);
}

void arrows_step()
{
    const uint64_t now = now_ms();
    const bool changed = arrow_settings(now);
    if (!g_set.on) {
        if (g_arrows_live) {
            clear_arrows();
            colour(-1);
            g_arrows_live = false;
            logf("arrows: off");
        }
        return;
    }
    if (!g_arrows_live) {
        for (const IconSig& sig : kIconSigs) {
            uint8_t now_bytes[sizeof sig.bytes] = {};
            if (!mem_read(base() + sig.rva, now_bytes, sizeof now_bytes)
                || std::memcmp(now_bytes, sig.bytes, sizeof sig.bytes)) {
                g_arrows_dead = true;
                logf("arrows: the game's icon code is not the one this was written for: no arrows");
                return;
            }
        }
        if (!g_thunk_number || !g_thunk_fade) {
            g_arrows_dead = true;
            logf("arrows: no Win64 stub for the icon functions: no arrows");
            return;
        }
        g_arrows_live = true;
        logf("arrows: on, %d m apart as far as %d m", g_set.spacing, g_set.reach);
    }
    if (changed)
        clear_arrows(); // laid afresh with the new spacing and reach
    if (g_colour != g_set.colour)
        colour(g_set.colour);
    if (now - g_looked >= 66) {
        g_looked = now;
        look(now);
    }
    if (g_target)
        for (int laid = 0; laid < kLayPerTick && g_want_next < g_want_n && !g_arrows_dead; ++g_want_next, ++laid) {
            Arrow* a = std::find_if(std::begin(g_arrows), std::end(g_arrows), [](const Arrow& r) { return r.slot < 0; });
            const Want& w = g_wants[g_want_next];
            if (a == std::end(g_arrows))
                break;
            a->anchor = w.anchor, a->pos = w.pos, a->dx = w.dx, a->dy = w.dy, a->ahead = w.ahead;
            a->phase = static_cast<uint8_t>(g_serial++ % 10);
            if (!lay(*a)) { // the game has none to spare: asked again at the next layout
                g_want_n = 0;
                break;
            }
        }
    // The race's wave: each arrow pulses once a second, a tenth of a second after the one before it.
    if (const uint64_t step = now / 100; step != g_pulse_step) {
        g_pulse_step = step;
        const uint32_t state = kStatePulse;
        const IconStates list{1, 1, &state, 0};
        for (const Arrow& a : g_arrows)
            if (g_set.pulse && a.slot >= 0 && a.shown && a.phase == step % 10 && ours(a)) {
                icon_call(base() + kIconStateRva, {static_cast<uint64_t>(static_cast<uint32_t>(a.slot)), reinterpret_cast<uint64_t>(&list)});
                icon_call(g_thunk_number, {static_cast<uint64_t>(static_cast<uint32_t>(a.slot)), 0, std::bit_cast<uint32_t>(kArrowSize)});
            }
    }
    // Strength: all of them fade together when they go or come, and each fades as the car reaches it.
    if (g_strength != g_target)
        g_strength += g_target > g_strength ? 1 : -1;
    for (Arrow& a : g_arrows) {
        if (a.slot < 0)
            continue;
        const float share = (a.ahead - kGone) / kFadeOver;
        const int near_step = share >= 1.0f ? kFull : share <= 0.0f ? 0 : static_cast<int>(std::ceil(share * kFull));
        const int want = near_step < g_strength ? near_step : g_strength;
        if (want == a.shown)
            continue;
        if (ours(a) && g_thunk_fade)
            icon_call(g_thunk_fade, {static_cast<uint64_t>(static_cast<uint32_t>(a.slot)), 0,
                                     std::bit_cast<uint32_t>(static_cast<float>(want) / kFull)});
        a.shown = static_cast<uint8_t>(want);
    }
    if (!g_strength && !g_target && g_arrows_out)
        clear_arrows();
}

void arrows_step_guarded(uintptr_t) { arrows_step(); }

// The arrows read the game's memory and call its icon code: a fault in either
// ends them, with the arrows already out left where they are.
void arrows_tick()
{
    if (g_arrows_dead)
        return;
    uint32_t signal = 0;
    uintptr_t at = 0;
    if (!H->memory_ext.run_guarded(H->memory_ext.ctx, &arrows_step_guarded, 0, &signal, &at)) {
        g_arrows_dead = true;
        logf("arrows: a fault in the game's icons or route: no arrows until the game restarts");
    }
}

// --- settings UI (menu rows, PengVIn settings tab and overlay panel) ---

constexpr int kZoomStep = 10, kZoomLeast = 30, kZoomMost = 300;
constexpr int kRows = 12;

const int kToggleDefaults[] = {1, 1, 0};
const char* const kLabels[kRows] = {
    "Preset",
    "Allow wrong-way roads",
    "Route to the better side of the pin",
    "Shortest distance, not quickest",
    "Avoid highways",
    "Minimap zoom on foot",
    "Minimap zoom driving",
    "Route arrows on the road",
    "Arrow colour",
    "Arrow spacing",
    "Arrow distance",
    "Arrows pulse",
};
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
constexpr int kPresetCount = static_cast<int>(std::size(kPresets));
const char* const kArrowColourNames[] = {"Route", "White", "Yellow", "Orange", "Red", "Pink", "Purple", "Blue", "Green", "Race pink"};
const char* const kHighways[] = {"Off", "Bicycles, scooters", "Always"};
struct Number {
    int otherwise, least, most, step;
};
Number kArrowNumbers[] = {{5, 3, 10, 1}, {200, 50, 600, 50}};

pengvin_config_id_t toggle_id(int i)
{
    return i == 0 ? cfg.ignore_one_way : i == 1 ? cfg.best_side : cfg.shortest_distance;
}
int get_toggle(int i) { return cfg_bool(toggle_id(i), kToggleDefaults[i]) ? 1 : 0; }
void set_toggle(int i, int value) { cfg_set_bool(toggle_id(i), value != 0); }

int arrow_colour()
{
    const int value = cfg_choice(cfg.arrows_colour, 7);
    return value < 0 || value >= kArrowColourCount ? 7 : value;
}

int preset()
{
    for (int p = 0; p < kPresetCount; ++p) {
        bool same = true;
        for (int i = 0; i < 3; ++i)
            same = same && (get_toggle(i) != 0) == (kPresets[p].values[i] != 0);
        if (same)
            return p;
    }
    return -1;
}

pengvin_config_id_t arrow_number_id(int row)
{
    return row == 9 ? cfg.arrows_spacing : cfg.arrows_distance;
}

// Left, right or Enter on the chosen row.
void change(int row, int by)
{
    if (row == 0) {
        const int now = preset();
        const Preset& next = kPresets[now < 0 ? 0 : (now + by + kPresetCount) % kPresetCount];
        for (int i = 0; i < 3; ++i)
            set_toggle(i, next.values[i]);
    } else if (row <= 3) {
        set_toggle(row - 1, !get_toggle(row - 1));
    } else if (row == 4) {
        cfg_set_choice(cfg.avoid_highways, (avoid_highways() + by + 3) % 3);
    } else if (row <= 6) {
        const pengvin_config_id_t id = row == 5 ? cfg.minimap_zoom : cfg.minimap_zoom_driving;
        const int percent = cfg_int(id, 100) / kZoomStep * kZoomStep + by * kZoomStep;
        cfg_set_int(id, percent < kZoomLeast ? kZoomLeast : percent > kZoomMost ? kZoomMost : percent);
    } else if (row == 7) {
        cfg_set_bool(cfg.arrows, !cfg_bool(cfg.arrows, true));
    } else if (row == 8) {
        cfg_set_choice(cfg.arrows_colour, (arrow_colour() + by + kArrowColourCount) % kArrowColourCount);
    } else if (row == 11) {
        cfg_set_bool(cfg.arrows_pulse, !cfg_bool(cfg.arrows_pulse, true));
    } else {
        const Number& n = kArrowNumbers[row - 9];
        const pengvin_config_id_t id = arrow_number_id(row);
        const int value = cfg_int(id, n.otherwise) + by * n.step;
        cfg_set_int(id, value < n.least ? n.least : value > n.most ? n.most : value);
    }
}

void value_text(int row, char* out, std::size_t size)
{
    if (row == 0) {
        const int p = preset();
        std::snprintf(out, size, "< %s >", p < 0 ? "Custom" : kPresets[p].name);
    } else if (row <= 3) {
        std::snprintf(out, size, "%s", get_toggle(row - 1) ? "ON" : "OFF");
    } else if (row == 4) {
        std::snprintf(out, size, "< %s >", kHighways[avoid_highways()]);
    } else if (row <= 6) {
        const pengvin_config_id_t id = row == 5 ? cfg.minimap_zoom : cfg.minimap_zoom_driving;
        std::snprintf(out, size, "< %d%% >", cfg_int(id, 100));
    } else if (row == 7) {
        std::snprintf(out, size, "%s", cfg_bool(cfg.arrows, true) ? "ON" : "OFF");
    } else if (row == 8) {
        std::snprintf(out, size, "< %s >", kArrowColourNames[arrow_colour()]);
    } else if (row == 11) {
        std::snprintf(out, size, "%s", cfg_bool(cfg.arrows_pulse, true) ? "ON" : "OFF");
    } else {
        std::snprintf(out, size, "< %d m >", cfg_int(arrow_number_id(row), kArrowNumbers[row - 9].otherwise));
    }
}

void apply_preset(int index)
{
    for (int i = 0; i < 3; ++i)
        set_toggle(i, kPresets[index].values[i]);
}

void on_preset_button(uintptr_t user, pengvin_config_id_t) { apply_preset(static_cast<int>(user)); }

// --- the in-game menu ---

std::atomic<bool> g_menu_open{false};
std::atomic<int> g_menu_row{0};

void on_open_action(uintptr_t, pengvin_action_id_t) { g_menu_open = !g_menu_open; }

void menu_close() { g_menu_open = false; }

bool on_key(uintptr_t, uint8_t vk, bool down, uint16_t, uint8_t)
{
    if (!down || !g_menu_open.load())
        return false;
    int row = g_menu_row.load();
    switch (vk) {
    case PENGVIN_VK_UP: row = (row + kRows - 1) % kRows; g_menu_row = row; return true;
    case PENGVIN_VK_DOWN: row = (row + 1) % kRows; g_menu_row = row; return true;
    case PENGVIN_VK_LEFT: change(row, -1); return true;
    case PENGVIN_VK_RIGHT:
    case PENGVIN_VK_RETURN: change(row, 1); return true;
    case PENGVIN_VK_BACK:
    case PENGVIN_VK_ESCAPE: menu_close(); return true;
    default: return false;
    }
}

float fit_text_scale(const pengvin_overlay_t* surface, float px)
{
    const char* sample = "The quick brown fox jumps over the lazy dog";
    const pengvin_utf8_t text = utf8(sample);
    const float want = 20.764f * px;
    float scale = px < 4.0f ? 0.25f : px > 256.0f ? 16.0f : px / 16.0f;
    float best = scale, miss = INFINITY;
    for (int step = 0; step < 4; ++step) {
        float width = 0.0f;
        surface->measure(surface->ctx, text, scale, &width, nullptr);
        if (!(width > 0.0f))
            break;
        const float m = std::fabs(width - want);
        if (m < miss) {
            miss = m;
            best = scale;
        }
        const float next = scale * want / width;
        scale = next < 0.25f ? 0.25f : next > 16.0f ? 16.0f : next;
    }
    return best;
}

float text_height(const pengvin_overlay_t* surface, float scale)
{
    float w = 0.0f, h = 0.0f;
    surface->measure(surface->ctx, utf8("Ag"), scale, &w, &h);
    return h;
}

void draw_text(const pengvin_overlay_t* surface, float x, float y, const char* text, float scale, float r, float g, float b, float a,
               int32_t align)
{
    surface->text(surface->ctx, x, y, utf8(text), scale, r, g, b, a, align);
}

void overlay_paint(uintptr_t, const pengvin_overlay_t* surface)
{
    if (!surface || !g_menu_open.load())
        return;
    const float vw = surface->width, vh = surface->height;
    if (!std::isfinite(vw) || !std::isfinite(vh) || vw <= 0.0f || vh <= 0.0f)
        return;
    // Sizes follow the output height, as the Windows panel follows the game window (1080 lines at 1.0).
    const float s = std::max(0.6f, vh / 1080.0f);
    const int kWidth = 460, kHeader = 46, kRowHeight = 34, kFooter = 30;
    const float x = 48.0f * s, y = 180.0f * s, w = static_cast<float>(kWidth) * s;
    const float h = static_cast<float>(kHeader + kRows * kRowHeight + kFooter) * s;
    const float alpha = 238.0f / 255.0f;

    auto rect = [&](float rx, float ry, float rw, float rh, float r, float g, float b, float a) {
        surface->rect(surface->ctx, rx, ry, rw, rh, r, g, b, a, 0.0f);
    };
    const float accent_r = 0.0f / 255.0f, accent_g = 140.0f / 255.0f, accent_b = 255.0f / 255.0f;
    const float text_r = 235.0f / 255.0f, text_g = 240.0f / 255.0f, text_b = 248.0f / 255.0f;
    const float dim_r = 130.0f / 255.0f, dim_g = 142.0f / 255.0f, dim_b = 160.0f / 255.0f;

    rect(x, y, w, h, 8.0f / 255.0f, 10.0f / 255.0f, 14.0f / 255.0f, alpha);
    rect(x, y, 4.0f * s, h, accent_r, accent_g, accent_b, alpha);
    rect(x, y + static_cast<float>(kHeader - 2) * s, w, 2.0f * s, accent_r, accent_g, accent_b, alpha);

    const float scale_title = fit_text_scale(surface, 22.0f * s);
    const float scale_row = fit_text_scale(surface, 17.0f * s);
    const float title_h = text_height(surface, scale_title);
    const float row_h = text_height(surface, scale_row);

    draw_text(surface, x + 18.0f * s, y + (static_cast<float>(kHeader - 2) * s - title_h) * 0.5f, "x3GPS", scale_title, accent_r, accent_g,
              accent_b, alpha, 0);
    draw_text(surface, x + w - 14.0f * s, y + (static_cast<float>(kHeader - 2) * s - title_h) * 0.5f, X3GPS_VERSION, scale_row, dim_r,
              dim_g, dim_b, alpha, 2);

    const int chosen_row = g_menu_row.load();
    for (int row = 0; row < kRows; ++row) {
        const float row_top = y + static_cast<float>(kHeader + row * kRowHeight) * s;
        const float row_hh = static_cast<float>(kRowHeight) * s;
        const bool chosen = row == chosen_row;
        if (chosen)
            rect(x + 4.0f * s, row_top, w - 4.0f * s, row_hh, accent_r, accent_g, accent_b, alpha);
        char value[48] = {};
        value_text(row, value, sizeof value);
        const bool off = row == 11 ? !cfg_bool(cfg.arrows_pulse, true)
            : row == 7 ? !cfg_bool(cfg.arrows, true)
            : row == 4 ? !avoid_highways()
            : row >= 1 && row <= 3 ? !get_toggle(row - 1) : false;
        const float ty = row_top + (row_hh - row_h) * 0.5f;
        draw_text(surface, x + 18.0f * s, ty, kLabels[row], scale_row, chosen ? 0.0f : text_r, chosen ? 0.0f : text_g,
                  chosen ? 0.0f : text_b, alpha, 0);
        draw_text(surface, x + w - 14.0f * s, ty, value, scale_row, chosen ? 0.0f : off ? dim_r : accent_r,
                  chosen ? 0.0f : off ? dim_g : accent_g, chosen ? 0.0f : off ? dim_b : accent_b, alpha, 2);
    }

    char key[64] = "Home";
    if (H && g_open_action && H->actions_ext.format_binding) {
        const std::size_t n = H->actions_ext.format_binding(H->actions_ext.ctx, g_open_action, reinterpret_cast<uint8_t*>(key),
                                                            sizeof key - 1);
        if (n > 0)
            key[n < sizeof key ? n : sizeof key - 1] = '\0';
        else
            std::snprintf(key, sizeof key, "Home");
    }
    char hint[128] = {};
    std::snprintf(hint, sizeof hint, "Up/Down move    Left/Right change    %s close", key);
    draw_text(surface, x + 18.0f * s, y + h - static_cast<float>(kFooter) * s + (static_cast<float>(kFooter) * s - row_h) * 0.5f, hint,
              scale_row, dim_r, dim_g, dim_b, alpha, 0);
}

// --- the tick, paused tick and entry ---

std::atomic<uint64_t> g_script_ticked_ms{0};
std::atomic<bool> g_ticking{false};

void tick_cost(double whole, double arrows, uint64_t at)
{
    static double sum = 0.0, worst = 0.0, arrows_sum = 0.0, arrows_worst = 0.0;
    static int ticks = 0;
    static uint64_t said = 0;
    sum += whole, arrows_sum += arrows, ++ticks;
    worst = whole > worst ? whole : worst;
    arrows_worst = arrows > arrows_worst ? arrows : arrows_worst;
    if (at - said < 60000)
        return;
    if (said)
        logf("tick: %.1f us mean, %.0f us worst; of which arrows %.1f us mean, %.0f us worst, %d out (%d ticks)", sum / ticks * kClockUs,
             worst * kClockUs, arrows_sum / ticks * kClockUs, arrows_worst * kClockUs, g_arrows_out, ticks);
    said = at;
    sum = worst = arrows_sum = arrows_worst = 0.0;
    ticks = 0;
}

void tick(uint64_t at)
{
    g_script_ticked_ms = at;
    const int64_t began = clock_now();
    small_bike(); // before on_tick, which plans again when it changes the settings
    on_tick();
    minimap();
    const int64_t before_arrows = clock_now();
    arrows_tick();
    const int64_t after = clock_now();
    tick_cost(static_cast<double>(after - began), static_cast<double>(after - before_arrows), at);
}

// Frame hook (RVA 0x00B0C990): runs on the game's main thread every frame,
// paused or not. When no script tick has come for half a second it runs
// paused_tick. Staged at its entry, which leaves alone x3Vice-style call
// redirects.
constexpr uint32_t kFrameRva = 0x00B0C990;
constexpr uint8_t kFrameBytes[6] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28}; // push rsi; push rdi; sub rsp, 28h

void frame_before(uintptr_t, pengvin_regs_t*)
{
    if (g_disabled || g_dead)
        return;
    if (now_ms() - g_script_ticked_ms.load() > 500 && !g_ticking.exchange(true)) {
        paused_tick();
        g_ticking = false;
    }
}

void on_tick_cb(uintptr_t, uint32_t frame, double, bool player_ready)
{
    if (g_disabled)
        return;
    // The host's tick runs on the title's script thread. Before the player is
    // ready the title is still loading and the game natives are not safe to call;
    // still record the script tick so the paused hook keeps quiet.
    (void)frame;
    if (!player_ready) {
        g_script_ticked_ms = now_ms();
        return;
    }
    const uint64_t at = now_ms();
    if (!g_ticking.exchange(true)) {
        tick(at);
        g_ticking = false;
    }
    // The Windows menu follows the game's window and closes when it loses focus.
    if (g_menu_open && H->keyboard.window_state && !(H->keyboard.window_state(H->keyboard.ctx) & PENGVIN_WINDOW_FOCUSED))
        menu_close();
}

void on_shutdown_cb(uintptr_t)
{
    logf("x3GPS " X3GPS_VERSION " stopped");
    g_menu_open = false;
}

// The Win64 stubs for the two icon functions taking a float (Win64 ABI puts the
// first floating argument in xmm0 and integer arguments in rcx, rdx, ...):
//   movd xmm0, r8d        ; the float bits, which call_win64 passes in r8
//   jmp [rip+0]; target   ; tail jump to the title function
// Called with {slot, part/0, float_bits}: rcx = slot, rdx = part, r8 = bits.
uintptr_t make_float_thunk(uintptr_t target)
{
    if (!H || !target)
        return 0;
    uint8_t code[19] = {0x66, 0x41, 0x0F, 0x6E, 0xC0, 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00};
    std::memcpy(code + 11, &target, 8);
    return H->hooks.alloc_near_stub ? H->hooks.alloc_near_stub(code, sizeof code) : 0;
}

bool stage_entry(uint32_t rva, const uint8_t* expected, std::size_t len, pengvin_hook_callback_fn before)
{
    if (!H || !H->hooks.stage_entry)
        return false;
    return H->hooks.stage_entry(H->hooks.ctx, base() + rva, expected, len, before, nullptr, 0, nullptr);
}

bool register_settings()
{
    if (!H || !H->config.register_bool)
        return false;
    const auto& c = H->config;
    const uintptr_t ctx = c.ctx;
    cfg.ignore_one_way = c.register_bool(ctx, utf8("ignore_one_way"), utf8("Allow wrong-way roads"),
                                         utf8("The route may go against one-way streets."), true, nullptr, 0);
    cfg.best_side = c.register_bool(ctx, utf8("best_side"), utf8("Route to the better side of the pin"),
                                    utf8("If a spot a few metres from your pin can be reached by a much shorter route, route there."), true,
                                    nullptr, 0);
    cfg.shortest_distance = c.register_bool(ctx, utf8("shortest_distance"), utf8("Shortest distance, not quickest"),
                                            utf8("Plans by metres, not by time."), false, nullptr, 0);
    const pengvin_utf8_t highways[] = {utf8("Off"), utf8("Bicycles, scooters"), utf8("Always")};
    cfg.avoid_highways = c.register_choice(ctx, utf8("avoid_highways"), utf8("Avoid highways"),
                                           utf8("Keep routes off highways: never, on a bicycle or a scooter, or in every vehicle."), highways,
                                           std::size(highways), 1, nullptr, 0);
    cfg.minimap_zoom = c.register_int(ctx, utf8("minimap_zoom"), utf8("Minimap zoom on foot"),
                                      utf8("Minimap zoom on foot, in percent of the game's own: 200 is twice as close, 50 shows twice as far."),
                                      100, kZoomLeast, kZoomMost, kZoomStep, nullptr, 0);
    cfg.minimap_zoom_driving = c.register_int(ctx, utf8("minimap_zoom_driving"), utf8("Minimap zoom driving"),
                                              utf8("The same while in a vehicle."), 100, kZoomLeast, kZoomMost, kZoomStep, nullptr, 0);
    cfg.arrows = c.register_bool(ctx, utf8("arrows"), utf8("Route arrows on the road"),
                                 utf8("Lays the game's race chevrons along the route to your waypoint while you drive."), true, nullptr, 0);
    const pengvin_utf8_t colours[] = {utf8("Route"), utf8("White"), utf8("Yellow"), utf8("Orange"), utf8("Red"), utf8("Pink"), utf8("Purple"),
                                      utf8("Blue"), utf8("Green"), utf8("Race pink")};
    cfg.arrows_colour = c.register_choice(ctx, utf8("arrows_colour"), utf8("Arrow colour"),
                                          utf8("The arrows' colour, in the game's own colour names (so colour-blind settings apply)."),
                                          colours, std::size(colours), 7, nullptr, 0);
    cfg.arrows_spacing = c.register_int(ctx, utf8("arrows_spacing"), utf8("Arrow spacing"),
                                        utf8("Metres from one arrow to the next, 3 to 10."), 5, 3, 10, 1, nullptr, 0);
    cfg.arrows_distance = c.register_int(ctx, utf8("arrows_distance"), utf8("Arrow distance"),
                                         utf8("How far ahead the arrows reach, 50 to 600 m. The game has about 67 arrows to give, so 5 m apart they reach 320 m."),
                                         200, 50, 600, 50, nullptr, 0);
    cfg.arrows_pulse = c.register_bool(ctx, utf8("arrows_pulse"), utf8("Arrows pulse"),
                                       utf8("Pulse the arrows in a wave that runs away from you; off leaves them still."), true, nullptr, 0);
    if (c.register_button) {
        for (int p = 0; p < kPresetCount; ++p) {
            char key[32] = {}, label[64] = {}, description[96] = {};
            std::snprintf(key, sizeof key, "preset_%d", p);
            std::snprintf(label, sizeof label, "Apply preset: %s", kPresets[p].name);
            std::snprintf(description, sizeof description, "Sets the three routing switches to the %s preset.", kPresets[p].name);
            c.register_button(ctx, utf8(key), utf8(label), utf8(description), &on_preset_button, static_cast<uintptr_t>(p));
        }
    }
    return cfg.ignore_one_way && cfg.best_side && cfg.shortest_distance && cfg.avoid_highways && cfg.minimap_zoom
        && cfg.minimap_zoom_driving && cfg.arrows && cfg.arrows_colour && cfg.arrows_spacing && cfg.arrows_distance && cfg.arrows_pulse;
}

bool register_action()
{
    if (!H || !H->actions.register_action)
        return false;
    pengvin_action_desc_t desc{};
    desc.size = sizeof desc;
    desc.id = utf8("open_menu");
    desc.label = utf8("Open the x3GPS menu");
    desc.description = utf8("Opens or closes the in-game x3GPS menu.");
    desc.default_key.vk = PENGVIN_VK_HOME;
    desc.default_key.modifiers = 0;
    desc.consume = true;
    desc.default_pad.buttons = 0;
    desc.callback = &on_open_action;
    desc.user = 0;
    g_open_action = H->actions.register_action(H->actions.ctx, &desc);
    return g_open_action != 0;
}

} // namespace

extern "C" __attribute__((visibility("default"))) bool pengvin_mod_entry(const pengvin_host_api_t* host, pengvin_mod_callbacks_t* callbacks)
{
    if (!host || !callbacks)
        return false;
    if (host->abi_version != PENGVIN_MOD_ABI_VERSION || host->size < sizeof(pengvin_host_api_t)
        || callbacks->size < sizeof(pengvin_mod_callbacks_t))
        return false;
    H = host;
    g_disabled = true;
    g_dead = false;

    logf("x3GPS " X3GPS_VERSION " loaded: waiting for the game");

    if (host->title_image_size != kImageSize) {
        logf("no 1.0.2.1 title was mapped (image size %x, expected %x): x3GPS does nothing", host->title_image_size, kImageSize);
    } else {
        const bool route_hook = stage_entry(kStartRouteRva, kStartRouteBytes, sizeof kStartRouteBytes, &start_route_before);
        if (!route_hook) {
            logf("the route start is not the expected code (another build, or already hooked): x3GPS does nothing");
        } else {
            const bool frame_hook = stage_entry(kFrameRva, kFrameBytes, sizeof kFrameBytes, &frame_before);
            if (!frame_hook)
                logf("the game's frame function is not the expected code: a setting changed on the pause map takes effect when the map is closed");
            g_thunk_number = make_float_thunk(base() + kIconNumberRva);
            g_thunk_fade = make_float_thunk(base() + kIconFadeRva);
            if (!g_thunk_number || !g_thunk_fade)
                logf("no Win64 stub could be placed for the icon functions: route arrows stay off");
            g_disabled = false;
            logf("x3GPS " X3GPS_VERSION ": improving waypoint routes");
        }
    }

    const bool settings_ok = register_settings();
    if (!settings_ok)
        logf("some settings could not be registered: defaults are used");
    if (!register_action())
        logf("the Open the x3GPS menu action could not be registered");

    callbacks->tick = &on_tick_cb;
    callbacks->overlay = &overlay_paint;
    callbacks->on_key = &on_key;
    callbacks->shutdown = &on_shutdown_cb;
    return true;
}
