// A check of the arrows' line geometry, without the game: `ctest` in the build folder runs it.
// What arrows.inc takes from x3gps.cpp is stubbed; nothing here calls the game.
#include <windows.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <string>

namespace {

struct Point {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};
struct Frame {
    std::uint64_t* args;
    std::uint64_t* returns;
    std::int32_t count;
    std::int32_t reserved;
};
struct Call {
    std::uint64_t args[16] = {}, returns[16] = {};
    int count = 0;
    void push_u64(std::uint64_t v) { args[count++] = v; }
    void push_point(Point) { count += 2; }
    bool run(std::uint32_t) { return false; }
};
std::uintptr_t g_base = 0;
std::wstring g_ini;
constexpr int kWaypointSlot = 0;
constexpr std::uint32_t n_player_ped = 0, n_in_vehicle = 0, n_has = 0, n_pending = 0;
void log(const char*, ...) {}
bool guarded(std::uintptr_t, Frame*) { return false; }
bool option(const wchar_t*, bool otherwise) { return otherwise; }
int ini_int(const wchar_t*, int otherwise) { return otherwise; }
bool slot_flag(std::uint32_t, int) { return false; }

enum class Wheel { Unknown, Other, Player };
Wheel g_wheel = Wheel::Player;
std::uint64_t g_vehicle[2]{};
#include "arrows.inc"

int g_failed = 0;
void expect(bool good, const char* what)
{
    if (!good) {
        std::printf("FAILED: %s\n", what);
        ++g_failed;
    }
}
bool near_to(float a, float b) { return std::fabs(a - b) < 0.01f; }

} // namespace

int main()
{
    // 100 m east, then 100 m north, then back west 3 m above the first leg (a road over the road).
    const Point line[] = {{0, 0, 0}, {100, 0, 0}, {100, 100, 0}, {0, 100, 10}, {0, 0, 10}, {100, 0, 10}};
    g_line_n = static_cast<int>(std::size(line));
    for (int i = 0; i < g_line_n; ++i) {
        g_line[i] = line[i];
        g_line_at[i] = i ? g_line_at[i - 1] + std::hypot(line[i].x - line[i - 1].x, line[i].y - line[i - 1].y, line[i].z - line[i - 1].z) : 0.0f;
    }
    const float end = g_line_at[g_line_n - 1];

    Point p = line_point(50.0f);
    expect(near_to(p.x, 50.0f) && near_to(p.y, 0.0f), "50 m along is halfway down the first leg");
    p = line_point(150.0f);
    expect(near_to(p.x, 100.0f) && near_to(p.y, 50.0f), "150 m along is halfway up the second leg");
    p = line_point(-5.0f);
    expect(near_to(p.x, 0.0f) && near_to(p.y, 0.0f), "before the line is its first point");
    p = line_point(end + 5.0f);
    expect(near_to(p.x, 100.0f) && near_to(p.z, 10.0f), "past the line is its last point");

    float off = 0.0f;
    float s = along_line({40.0f, 2.0f, 0.0f}, 0.0f, 80.0f, off);
    expect(near_to(s, 40.0f) && near_to(off, 2.0f), "a point 2 m beside the first leg");
    s = along_line({100.0f, 30.0f, 0.0f}, 0.0f, end, off);
    expect(near_to(s, 130.0f) && near_to(off, 0.0f), "a point on the second leg");
    s = along_line({40.0f, 0.0f, 10.0f}, 0.0f, end, off);
    expect(s > 300.0f && near_to(off, 0.0f), "a point on the road above is found there, not on the road below");
    s = along_line({40.0f, 0.0f, 0.0f}, 120.0f, 200.0f, off);
    expect(off > 50.0f, "a point is not found outside the stretch looked at");
    along_line({40.0f, 0.0f, 50.0f}, 0.0f, end, off);
    expect(off > 1e6f, "nothing at that height: far off");

    // The turns: from the line's shape, helped by directions like the game's: {point, points, kind, side}.
    find_turns(nullptr, 3);
    expect(g_turn_n == 2, "two sharp corners within reach, no directions: two turns");
    expect(std::fabs(g_turns[0].s - 100.0f) < 1.5f && g_turns[0].side == 1 && !g_turns[0].keep, "a left turn 100 m along");
    auto draw = [](std::initializer_list<Point> points) {
        g_line_n = 0;
        for (const Point& q : points) {
            g_line[g_line_n] = q;
            g_line_at[g_line_n] = g_line_n ? g_line_at[g_line_n - 1] + flat(q, g_line[g_line_n - 1]) : 0.0f;
            ++g_line_n;
        }
    };
    draw({{0, 0}, {60, 0}, {70, 3}, {80, 0}, {90, 3}, {150, 3}});
    const GpsTurn jogs[] = {{1, 1, 2, kGpsLeft}, {2, 1, 2, kGpsRight}, {3, 1, 3, kGpsLeft}, {4, 1, 3, kGpsRight}};
    find_turns(jogs, 4);
    expect(g_turn_n == 0, "lefts and rights on what is nearly a straight line: no turns");
    draw({{0, 0}, {80, 0}, {150, 49}}); // 35 degrees left
    find_turns(nullptr, 0);
    expect(g_turn_n == 0, "a bend in the road is no turn");
    const GpsTurn before_bend[] = {{0, 1, 0, 0}, {1, 1, 2, kGpsLeft}};
    find_turns(before_bend, 2);
    expect(g_turn_n == 1 && g_turns[0].side == 1, "the same bend is one where the game has a direction");
    draw({{0, 0}, {60, 0}, {80, 0}, {92, 4}, {100, 12}, {104, 24}, {104, 90}}); // a rounded corner, its direction 20 m early
    const GpsTurn early[] = {{1, 5, 2, kGpsLeft}};
    find_turns(early, 1);
    expect(g_turn_n == 1 && flat(g_turns[0].at, {97, 9}) < 4.0f, "the turn is in the middle of the bend, not where its direction begins");
    draw({{0, 0}, {60, 0}, {60, -30}, {150, -30}}); // right, then left 30 m on
    find_turns(nullptr, 0);
    expect(g_turn_n == 2 && g_turns[0].side == -1 && g_turns[1].side == 1, "right, then left at the next corner");
    draw({{0, 0}, {60, 0}, {60, -30}, {-40, -30}});
    find_turns(nullptr, 0);
    expect(g_turn_n == 2 && g_turns[0].side == -1 && g_turns[1].side == -1, "two rights 30 m apart are two turns");
    draw({{0, 0}, {60, 0}, {0, 0}});
    const GpsTurn u_turn[] = {{1, 1, 6, kGpsLeft}, {1, 2, 6, kGpsLeft}};
    find_turns(u_turn, 2);
    expect(g_turn_n == 1 && g_turns[0].side == 1, "a U-turn is one turn, to the side the game says");
    draw({{0, 0}, {80, 0}, {150, 0}});
    const GpsTurn fork[] = {{1, 1, 3, kGpsRight}};
    find_turns(fork, 1);
    expect(g_turn_n == 0, "a fork the route goes straight through: no turn");
    draw({{0, 0}, {80, 0}, {150, -18}}); // 14 degrees right
    find_turns(fork, 1);
    expect(g_turn_n == 1 && g_turns[0].keep && g_turns[0].side == -1 && near_to(g_turns[0].s, 80.0f), "an exit is a keep right, where it begins");

    // 100 m east, a left turn, 100 m north, a keep right.
    draw({{0, 0}, {100, 0}, {100, 100}, {130, 200}});
    const GpsTurn turns[] = {{0, 1, 0, 0}, {1, 1, 2, kGpsLeft}, {2, 1, 3, kGpsRight}, {3, 1, 7, kGpsLeft}, {99, 2, 2, kGpsLeft}};
    find_turns(turns, 5);
    expect(g_turn_n == 2 && g_turns[1].keep && g_turns[1].side == -1, "a left turn, then a keep right");

    // The sign over the left turn, come to eastwards: pointing north, facing back west.
    IconDesc d{};
    expect(pose_sign(g_turns[0], d) && near_to(d.x[0], 0.0f) && near_to(d.x[1], 1.0f) && near_to(d.y[0], -1.0f), "the sign points left and faces the driver");
    expect(pose_sign(g_turns[1], d) && d.x[0] > 0.7f && d.x[2] > 0.7f && near_to(d.y[1], -1.0f), "a keep right points up and right");

    // The signal, at 10 m/s: 40 m before the turn.
    Signal signal_now;
    choose_signal(signal_now, {50, 0, 0}, 50.0f, 0.0f, 10.0f);
    expect(signal_now.side == 0, "50 m before the turn: not yet");
    choose_signal(signal_now, {65, 0, 0}, 65.0f, 0.0f, 10.0f);
    expect(signal_now.side == 1, "35 m before the turn: left");
    choose_signal(signal_now, {65, 0, 0}, 65.0f, 0.0f, 0.0f);
    expect(signal_now.side == 1, "stopped at the lights: still left");
    choose_signal(signal_now, {100, 10, 0}, 110.0f, 0.0f, 10.0f);
    expect(signal_now.side == 1, "in the turn: still left");
    choose_signal(signal_now, {100, 20, 0}, 120.0f, 0.0f, 10.0f);
    expect(signal_now.side == 0, "through the turn: off");
    choose_signal(signal_now, {100, 30, 0}, 130.0f, 0.0f, 30.0f);
    expect(signal_now.side == -1, "faster, the next one is signalled from further away");
    choose_signal(signal_now, {150, 30, 0}, 130.0f, 50.0f, 30.0f);
    expect(signal_now.side == 0, "off the route: off");

    // The waypoint's route first, a mission's once the waypoint's has been gone for two seconds.
    expect(followed(false, true, 1000) == kMissionSlot, "no waypoint: the mission's route");
    g_follow = kMissionSlot;
    expect(followed(false, false, 1100) == kMissionSlot, "a mission's route planned anew is still followed");
    expect(followed(true, true, 1200) == kWaypointSlot, "a waypoint takes over at once");
    g_follow = kWaypointSlot;
    expect(followed(false, true, 1300) == kWaypointSlot, "a waypoint's route planned anew is still followed");
    expect(followed(false, true, 3300) == kMissionSlot, "the waypoint gone: back to the mission's route");
    g_set.mission = false;
    g_follow = kMissionSlot;
    expect(followed(false, true, 9000) == kWaypointSlot, "switched off: the waypoint's route only");

    std::printf(g_failed ? "%d check(s) failed\n" : "arrows: all checks passed\n", g_failed);
    return g_failed ? 1 : 0;
}
