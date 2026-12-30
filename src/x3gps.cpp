// x3GPS: makes the map's GPS take the shortest way to a waypoint. A standalone DLL for larp's mods
// folder, build 1.0.2.1: it needs no script extender (it ticks from one that is loaded, see "the
// tick"), and menu.cpp is its own in-game menu.
//
// The game routes to the road node nearest the pin, and a node a few metres away on the other
// carriageway can be reached by a route half as long (README.md has the measurements). So when the
// game asks for the waypoint's route, this mod asks for routes to points round the pin as well,
// in a route slot the game leaves unused, and re-aims the waypoint's route at the best of them. The
// pin itself stays where the player put it.
#pragma warning(push)
#pragma warning(disable : 4334) // its 1u << n, n at most 15, as an index
#include "gps-tools/router.h" // GPS-Tools by Broekmans, MIT: the search past stops and round areas. First: windows.h makes "small" a macro
#pragma warning(pop)
using fc::Dir;               // along.h takes it from there
#include "gps-tools/along.h"

#include <windows.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <functional>
#include <iterator>
#include <atomic>
#include <intrin.h>
#include <string>
#include <utility>
#include <vector>

#include "native_hook.hpp"
#include "voice.hpp"
#include "x3gps.hpp"

namespace {

// The title's "start a route" (GPS manager, request): every route of every slot begins here. It
// frees the request's destination when done; kStartInnerRva is the part of it that does not.
constexpr std::uint32_t kStartRouteRva = 0x2A780B0;
constexpr std::size_t kStartRouteStolen = 8; // push rsi; sub rsp, 20h; mov rsi, rdx
constexpr std::uint64_t kStartRouteHash = 0x08a8aa05626137bbULL; // FNV-1a 64 of those bytes
constexpr std::uint32_t kStartInnerRva = 0x2A780E0;

// A route request, as far as this needs it.
constexpr std::size_t kRequestBytes = 0x58;
constexpr std::size_t kSlot = 0x00;        // i8: which route slot
constexpr std::size_t kShow = 0x01;        // two bytes, 1 and 1 for the waypoint: 0 here for trial routes
constexpr std::size_t kDestination = 0x48; // pointer to the destination object
// The search's rules, a word of flags read from the title's code: with kOneWay set a link is only
// taken in its own direction, and with kByDistance set the cost is metres, not seconds.
constexpr std::size_t kRules = 0x18;
constexpr std::uint32_t kOneWay = 1u << 1, kByDistance = 1u << 2;
// The kinds of road node a route may pass, one bit per kind. Kind 0 is the highway (speed limits
// of 30 m/s along it, 17 on kind 2, the streets).
constexpr std::size_t kKinds = 0x24;
constexpr std::uint32_t kHighway = 1u << 0;
// A destination that is a blip: class pointer, kind (4) at +8, the blip's handle at +0x10.
constexpr std::size_t kDestinationBytes = 0x18;
constexpr std::uint8_t kBlipKind = 4;

// Slot 1 is the scripts' (missions), slot 2 RydeMe's: its fare and its driver's route. Trials in slot 2
// left a ride stuck on "Confirm Destination" (found by GTAVIMap, github.com/sizzlins/gtavimap-native, #40).
constexpr int kWaypointSlot = 0, kTrialSlot = 3;
constexpr std::uint32_t kHelperStyle = 0x1857A152; // "blip_style_objective", a style the game ships
constexpr float kRings[] = {14.0f, 28.0f};         // metres from the pin
constexpr int kDirections = 8;
constexpr int kTrials = kDirections * static_cast<int>(std::size(kRings));
constexpr float kEndSlack = 30.0f; // a trial route may end this much farther from the pin than the game's
constexpr float kMinGain = 60.0f;       // and be this many metres...
constexpr float kMinGainShare = 0.10f;  // ...and this share shorter than the game's own
constexpr float kTooShort = 150.0f;     // routes this short are left alone
constexpr float kClearGain = 0.25f;     // a trial this much shorter is the other carriageway: stop looking
constexpr std::uint64_t kTrialMs = 2500; // a trial with no route by then is given up
constexpr std::uint32_t joaat(const char* text)
{
    std::uint32_t h = 0;
    for (; *text; ++text) {
        h += static_cast<std::uint8_t>(*text);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}
constexpr std::uint32_t kHiddenModifier = joaat("blip_modifier_hidden"); // a blip modifier the game ships
static_assert(kHiddenModifier == 0xB946AEF0); // as the game's own scripts pass it

struct Point {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

// Settings: a change needs no restart, and the menu writes the same file. Reading the file is slow
// (it is opened and parsed for every value, which cost the tick 0.4 ms on average), so each value is
// kept and read again only after the file was written: twice a second it is asked when that was.
// The route hook's thread reads settings too, hence the lock.
std::wstring g_ini;
SRWLOCK g_ini_lock = SRWLOCK_INIT;

// Goes up each time the file is seen to have been written.
std::uint32_t ini_generation()
{
    static std::uint64_t looked = 0;
    static FILETIME written{};
    static std::uint32_t generation = 1;
    AcquireSRWLockExclusive(&g_ini_lock);
    if (const std::uint64_t now = GetTickCount64(); now - looked >= 500 || !looked) {
        looked = now ? now : 1;
        WIN32_FILE_ATTRIBUTE_DATA file{};
        GetFileAttributesExW(g_ini.c_str(), GetFileExInfoStandard, &file); // no file: all zero, as before
        if (CompareFileTime(&file.ftLastWriteTime, &written)) {
            written = file.ftLastWriteTime;
            ++generation;
        }
    }
    const std::uint32_t now_generation = generation;
    ReleaseSRWLockExclusive(&g_ini_lock);
    return now_generation;
}

// `name` is a string literal: values are kept by its address.
int ini_int(const wchar_t* name, int otherwise)
{
    struct Kept {
        const wchar_t* name;
        int otherwise, value;
        std::uint32_t generation;
    };
    static Kept kept[64];
    static int count = 0;
    const std::uint32_t generation = ini_generation();
    AcquireSRWLockExclusive(&g_ini_lock);
    Kept* k = std::find_if(kept, kept + count, [&](const Kept& e) { return e.name == name && e.otherwise == otherwise; });
    if (k == kept + count && count < static_cast<int>(std::size(kept)))
        kept[count++] = {name, otherwise, 0, 0};
    int value = 0;
    if (k < kept + count && k->generation == generation) {
        value = k->value;
    } else {
        value = static_cast<int>(GetPrivateProfileIntW(L"x3gps", name, otherwise, g_ini.c_str()));
        if (k < kept + count) {
            k->value = value;
            k->generation = generation;
        }
    }
    ReleaseSRWLockExclusive(&g_ini_lock);
    return value;
}
bool option(const wchar_t* name, bool otherwise) { return ini_int(name, otherwise) != 0; }

std::uintptr_t g_base = 0;
std::FILE* g_log = nullptr;
using StartRoute = void (*)(void*, std::uint8_t*);
StartRoute g_start_route = nullptr;

// What the hook saw last, for the tick to act on. The hook runs on a game thread.
SRWLOCK g_seen_lock = SRWLOCK_INIT;
struct Seen {
    std::uint8_t request[kRequestBytes];
    std::uint8_t destination[kDestinationBytes];
    void* manager;
    std::int32_t waypoint;
    bool fresh;
} g_seen{};
// The answer in use: while `g_answer_for` is the waypoint's blip, its routes go to `g_helper`.
std::int32_t g_answer_for = 0, g_helper = 0;
// The game builds its later requests for a pin from the one the slot kept, rules included, so rules
// this mod changed would come back as "the game's". The rules of the first request for a pin are
// the game's own; every later request for it starts from those again.
std::int32_t g_rules_for = 0;
std::uint32_t g_game_rules = 0, g_game_kinds = 0;
// No route can be had off the highways for this pin (it is on one, or the player is): they are allowed.
std::atomic<bool> g_with_highways{false};
// Who drives, as the tick last saw: a taxi or a RydeMe car goes by slot 0's route as well, so x3GPS
// changes it only while the player is at the wheel. Unknown (no tick yet, or a mod in its way) counts
// as driving, so that the route rules still work without a tick.
enum class Wheel { Unknown, Other, Player }; // Other: on foot, or a passenger
std::atomic<Wheel> g_wheel{Wheel::Unknown};
std::uint64_t g_vehicle[2]{}; // the vehicle the player drives, on the tick only: 0 when not at the wheel
std::atomic<bool> g_small_bike{false}; // the player's vehicle is a bicycle or a scooter, as the tick last saw

// The handlers of the natives this calls, by address: the mod is for one build anyway.
constexpr std::uint32_t n_has = 0x03C0D490,          // PATH::_HAS_ROUTE_IN_GPS_SLOT
                        n_pending = 0x03C0EE30,      // PATH::_IS_PENDING_ROUTE_IN_GPS_SLOT
                        n_length = 0x03C0C4B0,       // PATH::_GET_ROUTE_LENGTH_IN_GPS_SLOT
                        n_count = 0x03C0C0F0,        // PATH::_GET_POINTS_COUNT_OF_ROUTE_IN_GPS_SLOT
                        n_point = 0x03C0C090,        // PATH::_GET_POINT_OF_ROUTE_IN_GPS_SLOT
                        n_stop = 0x03C17590,         // PATH::_STOP_ROUTE_IN_GPS_SLOT
                        n_blip_coords = 0x044BE560,  // MAP::GET_BLIP_COORDS
                        n_set_blip_coords = 0x044C28C0, // MAP::SET_BLIP_COORDS
                        n_add_blip = 0x044BBFE0,     // MAP::BLIP_ADD_FOR_COORDS
                        n_remove_blip = 0x044C2080,  // MAP::REMOVE_BLIP
                        n_blip_scale = 0x044BCE30,   // HUD::SET_BLIP_SCALE
                        n_blip_modifier = 0x044BC2F0, // MAP::BLIP_ADD_MODIFIER
                        n_waypoint_active = 0x044C0DE0, // MAP::IS_WAYPOINT_ACTIVE
                        n_last_vehicle = 0x04501530, // PLAYER::GET_PLAYERS_LAST_VEHICLE
                        n_coords = 0x03C09D00,       // ENTITY::GET_ENTITY_COORDS
                        n_model = 0x03C0A460,        // ENTITY::GET_ENTITY_MODEL
                        n_is_bicycle = 0x04A89720,   // VEHICLE::IS_THIS_MODEL_A_BICYCLE
                        n_is_bike = 0x04A89780,      // VEHICLE::IS_THIS_MODEL_A_BIKE
                        n_top_speed = 0x04A866B0,    // VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED
                        n_player_ped = 0x04504480,   // PLAYER::PLAYER_PED_ID
                        n_vehicle_in = 0x04BF5050,   // PED::GET_VEHICLE_PED_IS_IN
                        n_seat = 0x04A85110,         // VEHICLE::GET_PED_IN_VEHICLE_SEAT
                        n_set_waypoint = 0x044C3730, // HUD::_SET_NEW_WAYPOINT_AT_COORD
                        n_node = 0x0445E500,         // PATH::GET_NTH_CLOSEST_VEHICLE_NODE_ID_WITH_HEADING
                        n_node_kind = 0x0445F680,    // PATH::_GET_VEHICLE_NODE_TYPE
                        n_node_speed = 0x0445EC50;   // PATH::_GET_ROAD_NODE_SPEED_LIMIT

void log(const char* format, ...)
{
    if (!g_log)
        return;
    va_list args;
    va_start(args, format);
    std::vfprintf(g_log, format, args);
    va_end(args);
    std::fputc('\n', g_log);
    std::fflush(g_log);
}

// avoid_highways: 0 never, 1 on a bicycle or a scooter, 2 in every vehicle.
int avoid_highways() { return ini_int(L"avoid_highways", 1); }

// The settings as bits: 1 best side, 2 wrong-way roads allowed, 4 shortest distance, 8 no highways
// (now, for the vehicle the player is in).
std::uint32_t settings()
{
    const int highways = avoid_highways();
    const bool avoid = highways == 2 || (highways == 1 && g_small_bike);
    return (option(L"best_side", true) ? 1u : 0u) | (option(L"ignore_one_way", true) ? 2u : 0u)
        | (option(L"shortest_distance", false) ? 4u : 0u) | (avoid ? 8u : 0u);
}

void apply_rules(std::uint8_t* request)
{
    if (g_wheel == Wheel::Other)
        return; // the game's own rules: a driver of the game's may go by this route
    const std::uint32_t now = settings();
    std::uint32_t rules = 0;
    std::memcpy(&rules, request + kRules, 4);
    if (now & 2)
        rules &= ~kOneWay;
    if (now & 4)
        rules |= kByDistance;
    std::memcpy(request + kRules, &rules, 4);
    if ((now & 8) && !g_with_highways) {
        std::uint32_t kinds = 0;
        std::memcpy(&kinds, request + kKinds, 4);
        kinds &= ~kHighway;
        std::memcpy(request + kKinds, &kinds, 4);
    }
}

void start_route(void* manager, std::uint8_t* request)
{
    std::uint8_t* destination = nullptr;
    if (request)
        std::memcpy(&destination, request + kDestination, 8);
    if (destination && request[kSlot] == kWaypointSlot && destination[8] == kBlipKind) {
        std::int32_t blip = 0;
        std::memcpy(&blip, destination + 0x10, 4);
        AcquireSRWLockExclusive(&g_seen_lock);
        if (blip != g_rules_for && blip != g_helper) {
            g_rules_for = blip;
            std::memcpy(&g_game_rules, request + kRules, 4);
            std::memcpy(&g_game_kinds, request + kKinds, 4);
        } else {
            std::memcpy(request + kRules, &g_game_rules, 4);
            std::uint32_t kinds = 0; // only the bits this mod clears: the game sets others itself
            std::memcpy(&kinds, request + kKinds, 4);
            kinds = (kinds & ~kHighway) | (g_game_kinds & kHighway);
            std::memcpy(request + kKinds, &kinds, 4);
        }
        if (blip == g_answer_for && g_helper) {
            std::memcpy(destination + 0x10, &g_helper, 4); // the game asks again for a pin already answered
        } else if (blip != g_helper) {
            std::memcpy(g_seen.request, request, kRequestBytes);
            std::memcpy(g_seen.destination, destination, kDestinationBytes);
            g_seen.manager = manager;
            g_seen.waypoint = blip;
            g_seen.fresh = true;
        }
        ReleaseSRWLockExclusive(&g_seen_lock);
    }
    if (request && request[kSlot] == kWaypointSlot)
        apply_rules(request); // after the copy above, which keeps the game's own rules
    while (!g_start_route) // called between the patch and the store of what it returned
        _mm_pause();
    g_start_route(manager, request);
}

// --- natives, on the tick only ---

// What a handler gets in rcx: where its argument cells are, where its result goes, how many cells.
struct Frame {
    std::uint64_t* args;
    std::uint64_t* returns;
    std::int32_t count;
    std::int32_t reserved;
};

std::atomic<bool> g_dead{false}; // a native faulted: nothing more is called

// False when the handler faulted. It may then still hold the natives' lock, which would stop every
// script: the lock's first qword has its owner's thread id in the high half and the depth is at +16.
bool guarded(std::uintptr_t handler, Frame* frame)
{
    auto* lock = reinterpret_cast<std::uint32_t*>(g_base + native_hook::kNativeLockRva);
    const bool held = lock[1] == GetCurrentThreadId();
    const std::uint32_t depth = held ? lock[4] : 0;
    __try {
        reinterpret_cast<void (*)(Frame*)>(handler)(frame);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        for (int i = 0; i < 16 && lock[1] == GetCurrentThreadId() && lock[4] > depth; ++i)
            reinterpret_cast<void (*)(void*)>(g_base + native_hook::kLockLeaveRva)(lock);
        return false;
    }
}

// Handlers store vectors with aligned AVX moves, hence the alignment.
struct Call {
    alignas(32) std::uint64_t args[16] = {};
    alignas(32) std::uint64_t returns[16] = {};
    int count = 0;
    void push_u64(std::uint64_t v) { args[count++] = v; }
    void push_i32(std::int32_t v) { push_u64(static_cast<std::uint32_t>(v)); }
    void push_u32(std::uint32_t v) { push_u64(v); }
    void push_f32(float v) { push_u64(std::bit_cast<std::uint32_t>(v)); }
    void push_point(Point p)
    {
        push_u64(std::bit_cast<std::uint32_t>(p.x) | static_cast<std::uint64_t>(std::bit_cast<std::uint32_t>(p.y)) << 32);
        push_u64(std::bit_cast<std::uint32_t>(p.z));
    }
    bool run(std::uint32_t native)
    {
        if (g_dead)
            return false;
        Frame frame{args, returns, count, 0};
        if (guarded(g_base + native, &frame))
            return true;
        g_dead = true;
        log("the native at %x faulted: x3GPS is off until the game restarts", native);
        return false;
    }
};

bool slot_flag(std::uint32_t native, int slot)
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
    return c.run(n_length) ? std::bit_cast<float>(static_cast<std::uint32_t>(c.returns[0])) : 0.0f;
}

bool route_end(int slot, Point& out)
{
    Call count;
    count.push_i32(slot);
    if (!count.run(n_count) || static_cast<std::int32_t>(count.returns[0]) < 1)
        return false;
    int last = static_cast<std::int32_t>(count.returns[0]) - 1;
    alignas(16) float at[4] = {};
    Call point;
    point.push_i32(slot);
    point.push_u64(reinterpret_cast<std::uint64_t>(&last));
    point.push_u64(reinterpret_cast<std::uint64_t>(at));
    if (!point.run(n_point) || !(point.returns[0] & 0xFF))
        return false;
    out = {at[0], at[1], at[2]};
    return true;
}

// Research ("test_kinds = 1"): the kinds of the road nodes along a slot's route, with how many
// of each and their mean speed limit, in the log.
void log_kinds(int slot)
{
    Call count;
    count.push_i32(slot);
    if (!count.run(n_count))
        return;
    const int points = static_cast<std::int32_t>(count.returns[0]);
    int seen[256] = {};
    float speed[256] = {};
    for (int i = 0; i < points; i += points > 400 ? points / 400 : 1) {
        int index = i;
        alignas(16) float at[4] = {};
        Call point;
        point.push_i32(slot);
        point.push_u64(reinterpret_cast<std::uint64_t>(&index));
        point.push_u64(reinterpret_cast<std::uint64_t>(at));
        if (!point.run(n_point))
            return;
        float heading = 0.0f;
        std::int32_t lanes = 0, kind = -1;
        Call node;
        node.push_point({at[0], at[1], at[2]});
        node.push_i32(1);
        node.push_u64(reinterpret_cast<std::uint64_t>(&heading));
        node.push_u64(reinterpret_cast<std::uint64_t>(&lanes));
        node.push_i32(1);
        node.push_f32(3.0f);
        node.push_u64(0);
        if (!node.run(n_node))
            return;
        const std::int32_t id = static_cast<std::int32_t>(node.returns[0]);
        if (id == -1 || (id & 0xFFFF) == 0xFFFF)
            continue;
        Call what, limit;
        what.push_i32(id);
        what.push_u64(reinterpret_cast<std::uint64_t>(&kind));
        limit.push_i32(id);
        limit.push_u64(0);
        if (!what.run(n_node_kind) || !limit.run(n_node_speed))
            return;
        ++seen[kind & 0xFF];
        speed[kind & 0xFF] += std::bit_cast<float>(static_cast<std::uint32_t>(limit.returns[0]));
    }
    for (int k = 0; k < 256; ++k)
        if (seen[k])
            log("  kind %d: %d nodes, %.1f m/s", k, seen[k], speed[k] / seen[k]);
}

void stop_route(int slot)
{
    Call c;
    c.push_i32(slot);
    c.run(n_stop);
}

bool blip_coords(std::int32_t blip, Point& out)
{
    Call c;
    c.push_i32(blip);
    if (!c.run(n_blip_coords))
        return false;
    out = {std::bit_cast<float>(static_cast<std::uint32_t>(c.returns[0])),
           std::bit_cast<float>(static_cast<std::uint32_t>(c.returns[0] >> 32)),
           std::bit_cast<float>(static_cast<std::uint32_t>(c.returns[1]))};
    return true;
}

void move_blip(std::int32_t blip, Point to)
{
    Call c;
    c.push_i32(blip);
    c.push_point(to);
    c.run(n_set_blip_coords);
}

void drop_helper()
{
    AcquireSRWLockExclusive(&g_seen_lock);
    std::int32_t blip = g_helper;
    g_helper = g_answer_for = 0;
    ReleaseSRWLockExclusive(&g_seen_lock);
    if (!blip)
        return;
    Call c;
    c.push_u64(reinterpret_cast<std::uint64_t>(&blip)); // REMOVE_BLIP takes the variable and zeroes it
    c.run(n_remove_blip);
}

// Starts a route in `slot` to blip `to`, with the rules of the waypoint's own request.
void ask(const Seen& from, int slot, std::int32_t to)
{
    std::uint8_t request[kRequestBytes], destination[kDestinationBytes];
    std::memcpy(request, from.request, kRequestBytes);
    std::memcpy(destination, from.destination, kDestinationBytes);
    std::memcpy(destination + 0x10, &to, 4);
    request[kSlot] = static_cast<std::uint8_t>(slot);
    apply_rules(request);
    if (slot != kWaypointSlot)
        request[kShow] = request[kShow + 1] = 0;
    const std::uint8_t* at = destination;
    std::memcpy(request + kDestination, &at, 8);
    // As a native that starts a route does it: holding the natives' lock.
    void* lock = reinterpret_cast<void*>(g_base + native_hook::kNativeLockRva);
    reinterpret_cast<void (*)(void*)>(g_base + native_hook::kLockEnterRva)(lock);
    reinterpret_cast<StartRoute>(g_base + kStartInnerRva)(from.manager, request);
    reinterpret_cast<void (*)(void*)>(g_base + native_hook::kLockLeaveRva)(lock);
}

bool waypoint_active()
{
    Call active;
    return active.run(n_waypoint_active) && (active.returns[0] & 0xFF);
}

#include "route.inc" // the route past stops and round the police
#include "stops.inc" // the stops, on the map and as the player passes them
#include "heat.inc"  // the areas the police watch
#include "drive.inc" // auto drive

bool past_stops_now() // the route goes past stops
{
    const Locked hold(g_route_lock);
    return !g_stops.empty();
}
bool to_go_round() // there is something to plan the route for that the game does not know
{
    const Locked hold(g_route_lock);
    return g_route_works && (!g_stops.empty() || !g_police.empty());
}

enum class Phase { Idle, Baseline, Trial };
Phase g_phase = Phase::Idle;
Seen g_job{};
Point g_pin, g_best;
float g_game_length = 0.0f, g_game_end = 0.0f, g_best_length = 0.0f; // g_game_end: its end's distance from the pin
int g_trial = 0;
std::uint64_t g_trial_began = 0, g_trials_began = 0, g_settings_read = 0, g_asked = 0;
bool g_clear = false; // a trial was clearly the better side
bool g_have_job = false;         // g_job is a waypoint's request
std::uint32_t g_settings = ~0u;  // as last seen by the tick
std::uint32_t g_paused_plan = ~0u; // the settings paused_tick last planned for, ~0 when it has not since a script's tick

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
    g_trial_began = GetTickCount64();
}

void finish()
{
    stop_route(kTrialSlot);
    g_phase = Phase::Idle;
    const float gain = g_game_length - g_best_length;
    if (g_best_length <= 0.0f || gain < kMinGain || gain < g_game_length * kMinGainShare) {
        log("kept the game's route, %.0f m (best other %.0f m, %.1f s)", g_game_length, g_best_length, (GetTickCount64() - g_trials_began) / 1000.0);
        drop_helper();
        return;
    }
    move_blip(g_helper, g_best);
    AcquireSRWLockExclusive(&g_seen_lock);
    g_answer_for = g_job.waypoint;
    ReleaseSRWLockExclusive(&g_seen_lock);
    ask(g_job, kWaypointSlot, g_helper);
    log("route %.0f m instead of %.0f m, aimed %.0f m from the pin (%.1f s)", g_best_length, g_game_length,
        std::hypot(g_best.x - g_pin.x, g_best.y - g_pin.y), (GetTickCount64() - g_trials_began) / 1000.0);
}

bool g_aside = false;     // the waypoint's route has been left to the game: the player is not driving
bool g_take_over = false; // the player drives again: plan the route again

// The tick while the player is not driving. The first one ends the better-side search, takes the
// helper blip away and gives the pin the route the game would have planned; the later ones only
// keep the newest request, for when the player drives again.
void stand_aside(bool fresh)
{
    if (fresh)
        g_have_job = true;
    if (g_aside)
        return;
    g_aside = true;
    g_take_over = false;
    const bool planned = settings() != 0 || g_helper || g_route_ours; // else the route is the game's own already
    if (g_phase == Phase::Trial)
        stop_route(kTrialSlot);
    drop_helper();
    g_phase = Phase::Idle;
    if (g_have_job && !waypoint_active())
        g_have_job = false;
    if (g_have_job && planned)
        ask(g_job, kWaypointSlot, g_job.waypoint);
    log("the player is not driving: the route is left to the game");
}

void on_tick()
{
    const bool paused_plan = g_paused_plan != ~0u; // that plan was the route alone: do it over, with the better side
    g_paused_plan = ~0u;
    AcquireSRWLockExclusive(&g_seen_lock);
    const bool fresh = g_seen.fresh;
    if (fresh) {
        g_job = g_seen;
        g_seen.fresh = false;
    }
    ReleaseSRWLockExclusive(&g_seen_lock);
    if (g_wheel == Wheel::Other) {
        stand_aside(fresh);
        return;
    }
    if (g_aside) {
        g_aside = false;
        g_take_over = settings() != 0 || to_go_round(); // kept over a fresh request, which was let through unchanged
        log("the player is driving");
    }
    if (fresh) { // a new pin: whatever was going on is for the old one
        if (g_phase == Phase::Trial)
            stop_route(kTrialSlot);
        drop_helper();
        g_phase = Phase::Baseline;
        g_have_job = true;
        g_with_highways = false;
        g_asked = GetTickCount64();
        log("waypoint %x", g_job.waypoint);
        return;
    }

    bool changed = false;
    if (const std::uint64_t at = GetTickCount64(); at - g_settings_read >= 500) { // twice a second: the settings are a file
        g_settings_read = at;
        const std::uint32_t now = settings();
        changed = now != g_settings && g_settings != ~0u;
        if (now != g_settings)
            log("settings: best side %s, wrong-way roads %s, %s, highways %s", now & 1 ? "on" : "off", now & 2 ? "on" : "off",
                now & 4 ? "shortest" : "quickest", now & 8 ? "avoided" : "allowed");
        g_settings = now;
    }
    changed = replan_wanted() || changed || paused_plan || g_take_over;
    g_take_over = false;
    if (g_phase == Phase::Idle && !g_helper && !(changed && g_have_job))
        return;

    if (!waypoint_active()) { // the pin is gone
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
        g_asked = GetTickCount64();
        ask(g_job, kWaypointSlot, g_job.waypoint);
        g_phase = Phase::Baseline;
        log("planning again");
        return;
    }

    if (g_phase == Phase::Baseline) { // no route is planned on foot: this waits for as long as it takes
        if (!route_ready(kWaypointSlot)) {
            // On foot the slot stays pending. Not pending and no route: there is none off the highways.
            if ((g_settings & 8) && !g_with_highways && GetTickCount64() - g_asked > 1500 && !slot_flag(n_has, kWaypointSlot)
                && !slot_flag(n_pending, kWaypointSlot)) {
                g_with_highways = true;
                g_asked = GetTickCount64();
                ask(g_job, kWaypointSlot, g_job.waypoint);
                log("no route off the highways: planning with them");
            }
            return;
        }
        g_game_length = route_length(kWaypointSlot);
        g_phase = Phase::Idle;
        log("route %.0f m", g_game_length);
        if (option(L"test_kinds", false))
            log_kinds(kWaypointSlot);
        if (!(settings() & 1) || g_route_ours || past_stops_now()) // a side of its own would undo what was planned
            return;
        Point game_end;
        if (g_game_length < kTooShort || !blip_coords(g_job.waypoint, g_pin) || !route_end(kWaypointSlot, game_end))
            return;
        g_game_end = std::hypot(game_end.x - g_pin.x, game_end.y - g_pin.y);
        Call add;
        add.push_u32(kHelperStyle);
        add.push_point(g_pin);
        const std::int32_t helper = add.run(n_add_blip) ? static_cast<std::int32_t>(add.returns[0]) : 0;
        if (!helper) {
            log("no helper blip");
            return;
        }
        AcquireSRWLockExclusive(&g_seen_lock);
        g_helper = helper;
        ReleaseSRWLockExclusive(&g_seen_lock);
        Call hide; // the helper is ours, not the player's: hidden, and no size in case it is not
        hide.push_i32(helper);
        hide.push_u32(kHiddenModifier);
        if (!hide.run(n_blip_modifier) || !(hide.returns[0] & 0xFF))
            log("the helper blip did not take the hidden modifier");
        Call shrink;
        shrink.push_i32(helper);
        shrink.push_f32(0.0f);
        shrink.run(n_blip_scale);
        g_best_length = 0.0f;
        g_trial = 0;
        g_clear = false;
        g_trials_began = GetTickCount64();
        g_phase = Phase::Trial;
        begin_trial();
    } else if (g_phase == Phase::Trial) {
        const bool ready = route_ready(kTrialSlot);
        if (!ready && GetTickCount64() - g_trial_began < kTrialMs)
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

// While the game is paused no script runs, so no tick comes, and a setting changed on the pause map
// would not show in the pin's route until the map was closed. This is the part of the tick that needs
// no script, run from the game's frame function (see "the tick while the game is paused"): twice a
// second, when the settings are not the ones the route was last planned for, plan the pin's route
// again. Only the route to the pin itself: the better side makes a blip, which waits for a script.
// It also runs when the game is not paused but no script tick comes at all (issue #7), so it learns
// the settings itself when no tick has yet.
void paused_tick()
{
    static std::uint64_t read = 0;
    const std::uint64_t at = GetTickCount64();
    if (g_wheel == Wheel::Other) // not driving: no setting changes the route
        return;
    const bool stops = g_settings != ~0u && replan_wanted();
    if (!stops && at - read < 500)
        return;
    read = at;
    const std::uint32_t now = settings();
    if (g_settings == ~0u) { // no script tick yet, maybe never (issue #7): these are the settings the game planned with
        g_settings = now;
        return;
    }
    if (!stops && now == (g_paused_plan != ~0u ? g_paused_plan : g_settings))
        return;
    AcquireSRWLockExclusive(&g_seen_lock);
    const Seen pin = g_seen; // the pin may have been set on this very map: g_job is as old as the last script tick
    ReleaseSRWLockExclusive(&g_seen_lock);
    Call active;
    if (!pin.manager || !active.run(n_waypoint_active) || !(active.returns[0] & 0xFF))
        return;
    g_paused_plan = now;
    ask(pin, kWaypointSlot, pin.waypoint);
    log("%s changed with no script tick (the game paused, or no tick yet): planning again", stops ? "the stops" : "settings");
}

// Ten times a second: whether the player is at the wheel. A fault here ends the test, not the
// routing: x3GPS then treats every route as the player's, as it did before it had the test.
void who_drives()
{
    static std::uint64_t read = 0;
    static bool broken = false;
    const std::uint64_t at = GetTickCount64();
    if (broken || at - read < 100)
        return;
    read = at;
    auto call = [](std::uint32_t native, Call& c) {
        Frame frame{c.args, c.returns, c.count, 0};
        if (guarded(g_base + native, &frame))
            return true;
        broken = true;
        g_wheel = Wheel::Unknown;
        log("the native at %x faulted: x3GPS cannot tell who drives, taxi rides included", native);
        return false;
    };
    Call me, in, seat;
    if (!call(n_player_ped, me) || !(me.returns[0] | me.returns[1]))
        return; // no player now: as it was
    in.push_u64(me.returns[0]); // an entity handle is two cells
    in.push_u64(me.returns[1]);
    in.push_u64(0); // the vehicle the player is in now, not the last one
    if (!call(n_vehicle_in, in))
        return;
    g_vehicle[0] = g_vehicle[1] = 0;
    if (!(in.returns[0] | in.returns[1])) {
        g_wheel = Wheel::Other;
        return;
    }
    seat.push_u64(in.returns[0]);
    seat.push_u64(in.returns[1]);
    seat.push_i32(-1); // the driver's
    if (!call(n_seat, seat))
        return;
    const bool player = seat.returns[0] == me.returns[0] && seat.returns[1] == me.returns[1];
    g_wheel = player ? Wheel::Player : Wheel::Other;
    if (player)
        g_vehicle[0] = in.returns[0], g_vehicle[1] = in.returns[1];
}

// Twice a second: whether the player's vehicle is a bicycle or a scooter. No route is planned on
// foot, so the vehicle the player was in last is the one a route is for.
constexpr float kScooterSpeed = 30.0f; // a motorbike with a top speed under this (m/s) is a scooter
void small_bike()
{
    static std::uint64_t read = 0, model_was = 0;
    const std::uint64_t at = GetTickCount64();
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
    const float top = speed.run(n_top_speed) ? std::bit_cast<float>(static_cast<std::uint32_t>(speed.returns[0])) : 0.0f;
    g_small_bike = is_bicycle || (is_bike && top > 0.0f && top < kScooterSpeed);
    log("vehicle %llx: %s, top speed %.1f m/s: %s", static_cast<unsigned long long>(model_was),
        is_bicycle ? "a bicycle" : is_bike ? "a motorbike" : "not a bike", top, g_small_bike ? "kept off highways" : "highways allowed");
}

// For tests driven from outside: "test_pin = X Y" in the settings puts the waypoint there, once per
// change of the line.
void test_pin()
{
    static std::uint32_t read = 0;
    static wchar_t was[48] = L"";
    wchar_t now[48];
    const std::uint32_t generation = ini_generation();
    if (generation == read) // the file was not written since
        return;
    read = generation;
    float x = 0.0f, y = 0.0f;
    GetPrivateProfileStringW(L"x3gps", L"test_pin", L"", now, 48, g_ini.c_str());
    if (!std::wcscmp(now, was) || std::swscanf(now, L"%f %f", &x, &y) != 2)
        return;
    std::wcscpy(was, now);
    Call set;
    set.push_f32(x);
    set.push_f32(y);
    set.push_f32(0.0f);
    set.push_i32(0);
    set.run(n_set_waypoint);
    log("test pin at %.0f %.0f", x, y);
}

#include "minimap.inc" // the minimap's place and size, and north up

// --- the minimap's zoom ---
//
// The minimap manager (a global pointer) points at the radar config in use at +0x498: a row of
// floats behind a name hash, of which the first is the zoom, larger being closer (seen in the game
// on 2026-12-09: 7.25 on foot and in a car alike; doubling it zoomed in at once). The natives
// HUD::SET_RADAR_ZOOM_TO_DISTANCE and SET_RADAR_ZOOM only hand a number to the HUD, which showed
// no change. So the zoom is that float times the setting, put back when the setting goes or the
// game changes config.
constexpr std::uint32_t kMinimapManagerRva = 0x74FC260;
constexpr std::size_t kRadarConfig = 0x498;
constexpr std::uint32_t n_in_vehicle = 0x04BF5E90; // PED::IS_PED_IN_ANY_VEHICLE
float* g_zoom_at = nullptr; // the float that is changed now
float g_zoom_was = 0.0f, g_zoom_put = 0.0f;
int g_zoom_percent = 100;
std::uint64_t g_zoom_read = 0;

// The game's memory, so under a guard: false when it was not there to read or write.
bool zoom(int percent)
{
    __try {
        auto* manager = *reinterpret_cast<std::uint8_t**>(g_base + kMinimapManagerRva);
        float* now = manager ? *reinterpret_cast<float**>(manager + kRadarConfig) : nullptr;
        if (g_zoom_at && (g_zoom_at != now || percent != g_zoom_percent)) {
            if (*g_zoom_at == g_zoom_put) // else the game wrote it since: leave its value
                *g_zoom_at = g_zoom_was;
            g_zoom_at = nullptr;
        }
        if (now && !g_zoom_at && percent != 100 && *now > 0.01f && *now < 1000.0f) {
            g_zoom_was = *now;
            g_zoom_put = *now = g_zoom_was * static_cast<float>(percent) / 100.0f;
            g_zoom_at = now;
        }
        g_zoom_percent = percent;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_zoom_at = nullptr;
        return false;
    }
}

// Five times a second: the zoom for on foot or for driving, in percent of the game's own.
void minimap()
{
    const std::uint64_t at = GetTickCount64();
    if (at - g_zoom_read < 200)
        return;
    g_zoom_read = at;
    minimap_settings();
    north(kMinimapManagerRva);
    auto setting = [](const wchar_t* name) {
        const int percent = ini_int(name, 100);
        return percent < 20 || percent > 500 ? 100 : percent;
    };
    const int foot = setting(L"minimap_zoom"), driving = setting(L"minimap_zoom_driving");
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
        log("minimap zoom %d %%", want);
    if (!zoom(want))
        log("the minimap's config was not there to change");
}

#include "arrows.inc" // the route arrows

// --- the tick ---
//
// With no script extender loaded to give one (see "a script extender's tick" below), the tick rides
// on natives the game's own scripts call all the time: their handlers are detoured (never PLAYER_PED_ID, which other mods such as PandaMart
// detour too; two detours on it recursed to a stack overflow), and a call that comes from the title's code (the script
// VM, so a script is current) runs the tick first, at most 60 times a second and on one thread at a
// time. Calls from other mods come from outside the title and pass straight through.
struct TickNative {
    const char* name;
    std::uint32_t rva;
    std::size_t stolen;
    std::uint64_t hash;
};
constexpr TickNative kTickNatives[] = {
    {"MISC::GET_GAME_TIMER", 0x03E85810, 5, 0xfd28db757896511cULL},
    {"MISC::GET_FRAME_TIME", 0x03E85740, 5, 0xfd28db757896511cULL},
    {"MOBILE::_CAN_PED_ENTER_MOBILE_PHONE_STATE", 0x04C12590, 6, 0x8f00ff00e3b4d353ULL},
};
using Handler = void (*)(Frame*);
Handler g_tick_original[std::size(kTickNatives)] = {};
std::atomic<bool> g_tick_seen[std::size(kTickNatives)] = {};
std::atomic_flag g_ticking = ATOMIC_FLAG_INIT;
std::atomic<std::uint64_t> g_ticked{0};
std::atomic<std::uint64_t> g_script_ticked{0}; // when a tick last ran, from either source: none for a while means paused
std::atomic<int> g_outside_calls{0};           // calls of the tick natives that did not come from the title,
std::atomic<void*> g_outside_caller{nullptr};  // and where the last one came from: for the log when no tick comes
std::atomic<bool> g_chained{false};            // a tick has come through another mod's hook on a tick native

// What the tick costs the game's thread, in the log once a minute: the whole of it and the arrows' part.
std::int64_t clock_now()
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}
void tick_cost(double whole, double arrows, std::uint64_t at)
{
    static double sum = 0.0, worst = 0.0, arrows_sum = 0.0, arrows_worst = 0.0;
    static int ticks = 0;
    static std::uint64_t said = 0;
    sum += whole, arrows_sum += arrows, ++ticks;
    worst = whole > worst ? whole : worst;
    arrows_worst = arrows > arrows_worst ? arrows : arrows_worst;
    if (at - said < 60000)
        return;
    LARGE_INTEGER per_second;
    QueryPerformanceFrequency(&per_second);
    const double us = 1e6 / static_cast<double>(per_second.QuadPart);
    if (said)
        log("tick: %.1f us mean, %.0f us worst; of which arrows %.1f us mean, %.0f us worst, %d out (%d ticks)", sum / ticks * us,
            worst * us, arrows_sum / ticks * us, arrows_worst * us, g_arrows_out, ticks);
    said = at;
    sum = worst = arrows_sum = arrows_worst = 0.0;
    ticks = 0;
}

// One tick. Its caller sees that only one runs at a time, on a thread where natives may be called.
void tick(std::uint64_t at)
{
    g_script_ticked = at;
    const std::int64_t began = clock_now();
    test_pin();
    who_drives(); // both before on_tick, which plans again when they change
    small_bike();
    stops_tick();
    heat_tick();
    drive_tick();
    on_tick();
    minimap();
    const std::int64_t before_arrows = clock_now();
    arrows_tick();
    const std::int64_t after = clock_now();
    tick_cost(static_cast<double>(after - began), static_cast<double>(after - before_arrows), at);
}

std::uint32_t g_image_size = native_hook::kImageSize; // larger in a runner's converted copy of the title
bool in_title(const void* at) { return reinterpret_cast<std::uintptr_t>(at) - g_base < g_image_size; }

extern "C" IMAGE_DOS_HEADER __ImageBase;
bool in_self(const void* at)
{
    const auto base = reinterpret_cast<std::uintptr_t>(&__ImageBase);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + __ImageBase.e_lfanew);
    return reinterpret_cast<std::uintptr_t>(at) - base < nt->OptionalHeader.SizeOfImage;
}

// Whether a call of a tick native that did not come straight from the title came from it through
// another mod's hook on the same native. Such a mod (Leonida Exchange's VISE adapter and PandaMart v7
// were seen to, issue #7) detours the handler after x3GPS: the title calls its hook, which calls
// x3GPS's, so the return address is in that mod and the title's script VM is a frame or two further
// up. A mod's own call, from its own thread or script, has no title frame that close.
bool through_a_hook()
{
    constexpr int kFrames = 8, kOthers = 3; // x3GPS's own frames, then at most three of other modules
    void* frames[kFrames];
    const USHORT got = RtlCaptureStackBackTrace(0, kFrames, frames, nullptr);
    int others = 0;
    for (USHORT i = 0; i < got; ++i) {
        if (in_self(frames[i]))
            continue;
        if (in_title(frames[i]))
            return true;
        if (++others == kOthers)
            return false;
    }
    return false;
}

// The one place the title's script VM calls every native handler: vzeroupper; call r15. PandaMart v7
// (phonemod-v7.dll) puts a call to a stub of its own there, and the stub calls the handler from
// PandaMart's code: a stub in memory of no module, with no unwind data, so through_a_hook cannot
// walk past it (issue #7). While that site is not the title's own code, a script's native call
// reaches x3GPS's detour from whichever mod hooked it, so the caller's module says nothing.
constexpr std::uint32_t kDispatchRva = 0x03DE750B;
constexpr std::uint8_t kDispatch[] = {0xC5, 0xF8, 0x77, 0x41, 0xFF, 0xD7};
bool dispatch_hooked() { return std::memcmp(reinterpret_cast<const void*>(g_base + kDispatchRva), kDispatch, sizeof kDispatch) != 0; }

void tick_from(void* caller, int which)
{
    static thread_local bool inside = false; // the tick calls natives itself
    if (inside || g_dead)
        return;
    const std::uint64_t at = GetTickCount64();
    if (at - g_ticked < 16) // the cheap test first: these natives are called thousands of times a second
        return;
    if (!in_title(caller) && !in_self(caller)) {
        if (!dispatch_hooked() && !through_a_hook()) {
            ++g_outside_calls;
            g_outside_caller = caller;
            return;
        }
        if (!g_chained.exchange(true)) {
            char from[MAX_PATH] = "memory of no module";
            HMODULE module = nullptr;
            if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                   static_cast<const wchar_t*>(caller), &module) && module)
                GetModuleFileNameA(module, from, MAX_PATH);
            log("%s reaches x3GPS through another mod (%s%s): ticking through its hook", kTickNatives[which].name, from,
                dispatch_hooked() ? ", which hooks the script VM's native calls" : "");
        }
    }
    if (g_ticking.test_and_set())
        return;
    g_ticked = at;
    inside = true;
    if (!g_tick_seen[which].exchange(true))
        log("ticks come from %s", kTickNatives[which].name);
    tick(at);
    inside = false;
    g_ticking.clear();
}

template <int N> void tick_hook(Frame* frame)
{
    while (!g_tick_original[N]) // called between the patch and the store of what it returned
        _mm_pause();
    tick_from(_ReturnAddress(), N);
    g_tick_original[N](frame);
}
constexpr Handler kTickHooks[std::size(kTickNatives)] = {&tick_hook<0>, &tick_hook<1>, &tick_hook<2>};

HMODULE g_self = nullptr;
std::wstring beside(const wchar_t* file)
{
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(g_self, path, MAX_PATH);
    std::wstring dir(path);
    return dir.substr(0, dir.find_last_of(L'\\') + 1) + file;
}

// --- the tick while the game is paused ---
//
// This title function runs on the game's main thread every frame, paused or not: it is the one that
// leaves the game's update out while paused (x3Vice's address table has it as pause_safe_tick). When
// no script tick has come for half a second it runs paused_tick. Detoured at its start, which leaves
// alone the call to it that x3Vice redirects.
constexpr std::uint32_t kFrameRva = 0x00B0C990;
constexpr std::size_t kFrameStolen = 6; // push rsi; push rdi; sub rsp, 28h
constexpr std::uint64_t kFrameHash = 0x8f010f00e3b4ee83ULL; // FNV-1a 64 of those bytes
void (*g_frame)() = nullptr;

void frame_hook()
{
    while (!g_frame) // called between the patch and the store of what it returned
        _mm_pause();
    if (!g_dead && GetTickCount64() - g_script_ticked > 500 && !g_ticking.test_and_set()) {
        paused_tick();
        g_ticking.clear();
    }
    g_frame();
}

// --- the game's copy of its icons for drawing ---
//
// Each frame, on another thread than the scripts', the game copies its icons to the list it draws.
// Whatever changes an icon takes the icons' lock, but this copy does not, so an arrow being removed at
// that moment was copied without its definition and the game crashed drawing it, at RVA 0x39F8CC5, or
// crashed in the copy itself, on what the removal had freed (issue #22, found by lucas-martinati).
// So the copy is run holding that lock: then no icon changes
// under it, x3GPS's or the game's own. It cannot deadlock: under the lock the copy only computes and
// takes and gives back memory, as the icon functions themselves do.
constexpr std::uint32_t kIconCopyRva = 0x0022B040, kIconLockRva = 0x91607F0;
constexpr std::size_t kIconCopyStolen = 6; // push r15; push r14; push r12
constexpr std::uint64_t kIconCopyHash = 0xfe94e8447ef08eb7ULL; // FNV-1a 64 of those bytes
std::atomic<void (*)()> g_icon_copy{nullptr};

void icon_copy_hook()
{
    void (*copy)() = nullptr;
    while (!(copy = g_icon_copy)) // called between the patch and the store of what it returned
        _mm_pause();
    void* lock = reinterpret_cast<void*>(g_base + kIconLockRva);
    reinterpret_cast<void (*)(void*)>(g_base + native_hook::kLockEnterRva)(lock);
    copy();
    reinterpret_cast<void (*)(void*)>(g_base + native_hook::kLockLeaveRva)(lock);
}

// --- a script extender's tick ---
//
// ViceHook runs a function registered with it on the game's script thread, and VISE ships a
// ViceHook.dll with the same two exports. When one is loaded the tick comes from there and no native
// is detoured for it: those detours are where x3GPS and other mods get in each other's way. The
// exports are looked up by name in the running game, so x3GPS links to neither and runs without them.
using ScriptWait = void (*)(DWORD);
using ScriptRegister = void (*)(HMODULE, void (*)());
ScriptWait g_extender_wait = nullptr;
std::atomic<bool> g_extender_ticked{false};

void extender_script()
{
    log("ticks come from ViceHook's script thread");
    g_extender_ticked = true;
    for (int idle = 0; idle < 1000;) {
        if (!g_dead && !g_ticking.test_and_set()) {
            tick(GetTickCount64());
            g_ticking.clear();
        }
        const std::uint64_t before = GetTickCount64();
        g_extender_wait(16);
        // A wait that returns at once (VISE's does when its host is gone) would hold the game's script
        // thread in this loop for ever.
        idle = GetTickCount64() == before ? idle + 1 : 0;
    }
    log("ViceHook's scriptWait does not wait: x3GPS stops ticking (no better side, minimap zoom or arrows)");
}

// True when the tick was handed to a loaded script extender.
bool extender_tick()
{
    // It is loaded after x3GPS: VISE attached its ViceHook.dll more than two seconds after the title's
    // code was there (seen 2026-12-19), and beside VISE x3GPS's own tick natives gave no tick. So ten
    // seconds, and two minutes when VISE is in the game. Nothing needs a tick this early.
    const int tries = GetModuleHandleW(L"vise_core.dll") ? 2400 : 200;
    HMODULE vice = GetModuleHandleW(L"ViceHook.dll");
    if (!vice)
        log("waiting up to %d s for ViceHook.dll%s before using x3GPS's own tick", tries / 20,
            tries > 200 ? " (VISE is loaded and may bring one)" : "");
    for (int i = 0; i < tries && !vice && !(vice = GetModuleHandleW(L"ViceHook.dll")); ++i)
        Sleep(50);
    if (!vice)
        return false;
    const FARPROC wait = GetProcAddress(vice, "scriptWait"), enrol = GetProcAddress(vice, "scriptRegister");
    if (!wait || !enrol) {
        log("ViceHook.dll is loaded but has no scriptRegister and scriptWait: x3GPS uses its own tick");
        return false;
    }
    g_extender_wait = std::bit_cast<ScriptWait>(wait);
    std::bit_cast<ScriptRegister>(enrol)(g_self, &extender_script);
    return true;
}

// larp loads its mods before the title is mapped: wait for the title, then for its code.
DWORD WINAPI start(void*)
{
    g_ini = beside(L"x3gps.ini");
    g_log = _wfopen(beside(L"x3gps.log").c_str(), L"w");
    log("x3GPS " X3GPS_VERSION " loaded: waiting for the game");
    x3gps_menu(g_self);
    for (int i = 0; i < 12000 && !(g_base = native_hook::title_base(kStartRouteRva, kStartRouteStolen, kStartRouteHash)); ++i) // ten minutes
        Sleep(50);
    if (!g_base) {
        log("no 1.0.2.1 title was mapped: x3GPS does nothing");
        return 0;
    }
    g_image_size = native_hook::image_size(g_base);
    if (g_image_size != native_hook::kImageSize)
        log("the title is a converted copy, 0x%X bytes in memory", g_image_size);
    for (int i = 0; i < 1200 && !g_start_route; ++i) { // a minute
        g_start_route = static_cast<StartRoute>(
            native_hook::detour(g_base + kStartRouteRva, kStartRouteStolen, kStartRouteHash, &start_route));
        if (!g_start_route)
            Sleep(50);
    }
    if (!g_start_route) {
        log("the route start is not the expected code (another build, or already hooked): x3GPS does nothing");
        return 0;
    }
    g_frame = static_cast<void (*)()>(native_hook::detour(g_base + kFrameRva, kFrameStolen, kFrameHash, &frame_hook));
    if (!g_frame)
        log("the game's frame function is not the expected code: a setting changed on the pause map takes effect when the map is closed");
    g_icon_copy = reinterpret_cast<void (*)()>(
        native_hook::detour(g_base + kIconCopyRva, kIconCopyStolen, kIconCopyHash, reinterpret_cast<void*>(&icon_copy_hook)));
    if (!g_icon_copy)
        log("the game's copy of its icons is not the expected code: with arrows on, the game may rarely crash as one is removed");
    if (is_function(kShowMarkerRva, kShowMarkerCode, sizeof kShowMarkerCode))
        g_close_markers = reinterpret_cast<void (*)()>(native_hook::detour(g_base + kCloseMarkersRva, kCloseMarkersStolen, fnv(kCloseMarkersCode, kCloseMarkersStolen), reinterpret_cast<void*>(&close_markers_hook)));
    g_line_works = g_close_markers != nullptr;
    if (!g_line_works)
        log("line: the game's marker code is not as expected: arrows instead of a line");
    install_minimap();
    g_route_works = install_route();
    if (!g_route_works)
        log("route: the game's planning code is not as expected (another mod, such as GPS-Tools, in it?): no stops and no way round the police");
    g_icons_work = g_route_works && install_icons();
    g_stops_work = g_icons_work && install_stops();
    g_stops_state = g_stops_work ? kStopsOn : g_icons_work ? kStopsNoClicks : kStopsOff;
    log(g_stops_work       ? "stops: on"
            : g_icons_work ? "stops: the map's code is not as expected (another mod in it?): clicks on it add none, the menu can"
                           : "stops: off");
    install_heat();
    if (extender_tick()) {
        log("x3GPS " X3GPS_VERSION ": improving waypoint routes, with ViceHook's tick");
        for (int i = 0; i < 6000 && !g_extender_ticked; ++i) // five minutes
            Sleep(50);
        if (!g_extender_ticked)
            log("ViceHook has not run x3GPS's script in five minutes: until it does there is no better side, minimap zoom or arrows");
        return 0;
    }
    int ticks = 0;
    for (std::size_t i = 0; i < std::size(kTickNatives); ++i) {
        const TickNative& n = kTickNatives[i];
        g_tick_original[i] = static_cast<Handler>(native_hook::detour(g_base + n.rva, n.stolen, n.hash, kTickHooks[i]));
        if (g_tick_original[i])
            ++ticks;
        else
            log("%s is not the expected code: no tick from it", n.name);
    }
    log(ticks ? "x3GPS " X3GPS_VERSION ": improving waypoint routes" : "x3GPS " X3GPS_VERSION ": route rules only, nothing to tick from (no better side, no minimap zoom)");
    for (int i = 0; ticks && i < 1200 && !g_ticked; ++i) // a minute: players quit long before five
        Sleep(50);
    if (ticks && !g_ticked) {
        char from[MAX_PATH] = "memory of no module";
        HMODULE module = nullptr;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               static_cast<const wchar_t*>(g_outside_caller.load()), &module) && module)
            GetModuleFileNameA(module, from, MAX_PATH);
        log("no tick in a minute (no better side, minimap zoom or arrows until one comes): the tick natives were called %d times from outside the title%s%s",
            g_outside_calls.load(), g_outside_calls ? ", last from " : "", g_outside_calls ? from : "");
    }
    return 0;
}

} // namespace

const wchar_t* x3gps_ini() { return g_ini.c_str(); }
void x3gps_do(Do what) { g_do = what; }
int x3gps_find_metres()
{
    g_menu_open_at = GetTickCount64(); // measured only for as long as someone looks
    return g_find_metres;
}
COLORREF x3gps_colour(int which) { return g_looks[which]; }
int x3gps_stops() { return g_stops_state; }
int x3gps_auto() { return g_auto ? kAutoOn : g_auto_said.load(); }
void x3gps_log(const char* line) { log("%s", line); }

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, void*)
{
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = self;
        DisableThreadLibraryCalls(self);
        if (HANDLE thread = CreateThread(nullptr, 0, &start, nullptr, 0, nullptr))
            CloseHandle(thread);
    }
    return TRUE;
}
