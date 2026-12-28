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

#include "voice.hpp"
void voice_say(int, int, int, int) {}
bool voice_busy() { return false; }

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
struct Seen {
    std::int32_t waypoint = 0;
} g_job;
bool waypoint_active() { return false; }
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

// Drives along a route at `speed` as the game would show it, with the points passed dropped, and
// gives every line said: "gone" metres from the start and which clips. A line takes two and a half seconds.
struct Said {
    float gone;
    Words words;
};
int drive(Talk& talk, const Point* route, int points, float speed, Said* said, int most, std::int32_t waypoint, std::uint64_t& now, float from = 0.0f)
{
    int n = 0;
    std::uint64_t quiet_at = 0;
    float total = 0.0f;
    for (int i = 1; i < points; ++i)
        total += flat(route[i - 1], route[i]);
    g_turn_reach = kTalkReach;
    for (float gone = from; gone < total; gone += speed * 0.066f, now += 66) {
        float at[32] = {};
        int first = 0;
        for (int i = 1; i < points; ++i) {
            at[i] = at[i - 1] + flat(route[i - 1], route[i]);
            if (at[i] <= gone)
                first = i;
        }
        g_line_n = 0;
        for (int i = first; i < points && (!g_line_n || g_line_at[g_line_n - 1] <= kTalkReach + 40.0f); ++i) {
            g_line[g_line_n] = route[i];
            g_line_at[g_line_n++] = at[i] - at[first];
        }
        g_line_whole = first + g_line_n == points;
        if (g_line_n < 2)
            break;
        find_turns(nullptr, 0);
        const Point car = line_point(gone - at[first]);
        const Words words = choose_words(talk, {car, gone - at[first], 0.0f, speed, waypoint, g_line_whole, now < quiet_at, now});
        if (words.clip < 0)
            continue;
        if (n < most)
            said[n] = {gone, words};
        ++n;
        quiet_at = now + (words.clip == kClipChime ? 550 : 2500);
    }
    return n;
}

void test_talk()
{
    // 600 m east, left, 50 m north, right, 400 m east, right, 300 m south to the end.
    const Point route[] = {{0, 0}, {200, 0}, {400, 0}, {600, 0}, {600, 50}, {800, 50}, {1000, 50}, {1000, -100}, {1000, -250}};
    const int points = static_cast<int>(std::size(route));
    Said said[16];
    std::uint64_t now = 100000;
    Talk talk;
    auto is = [&](int i, int clip, int then, float least, float most) {
        const bool good = said[i].words.clip == clip && said[i].words.then == then && said[i].gone >= least && said[i].gone <= most;
        if (!good)
            std::printf("  line %d is clip %d, %d at %.0f m\n", i, said[i].words.clip, said[i].words.then, said[i].gone);
        return good;
    };
    int n = drive(talk, route, points, 15.0f, said, 16, 7, now);
    expect(n == 7, "in town: the start, two calls, three chimes and the arrival");
    expect(is(0, kClipStart, -1, 0, 5), "a new waypoint is announced at once");
    expect(is(1, clip_lead(2, kActLeft), clip_then(kActRight), 395, 415), "left in two hundred yards, then right, in one breath");
    expect(is(2, kClipChime, -1, 570, 590), "the chime at the first corner");
    expect(is(3, kClipChime, -1, 620, 640), "the second corner has only its chime");
    expect(is(4, clip_call(2, kActRight), -1, 845, 865), "right in two hundred yards");
    expect(is(5, kClipChime, -1, 1020, 1040), "the chime at the last corner");
    expect(is(6, kClipArrived, -1, 1310, 1335), "arrived");

    talk = {};
    n = drive(talk, route, points, 45.0f, said, 16, 8, now);
    expect(is(1, clip_lead(4, kActLeft), clip_then(kActRight), 190, 215), "at speed: called from four hundred yards");
    expect(is(2, clip_lead(2, kActLeft), clip_then(kActRight), 350, 420), "and once more nearer");

    talk = {};
    n = drive(talk, route, points, 15.0f, said, 16, 9, now, 560.0f);
    expect(is(0, kClipStart, -1, 555, 565) && n > 1 && said[1].words.clip != clip_call(2, kActLeft), "a waypoint set just before a turn");

    // A mission's route: the turns only.
    talk = {};
    n = drive(talk, route, points, 15.0f, said, 16, 0, now);
    expect(n == 5 && is(0, clip_lead(2, kActLeft), clip_then(kActRight), 395, 415), "a mission's route: no start and no arrival");

    // The same corner come to again is called again; while something is said, nothing is.
    talk = {};
    talk.route = 7;
    now += 60000;
    n = drive(talk, route, points, 15.0f, said, 16, 7, now);
    const int before = n;
    now += 5000;
    n = drive(talk, route, points, 15.0f, said, 16, 7, now);
    expect(before == 6 && n == 6, "the same way again: the same calls again");

    // U-turn, close: a word without a distance.
    const Point back[] = {{0, 0}, {30, 0}, {-200, 0}};
    talk = {};
    talk.route = 7;
    n = drive(talk, back, 3, 8.0f, said, 16, 7, now);
    expect(n >= 1 && is(0, clip_call(0, kActUTurn), -1, 0, 5), "a U-turn 30 m on");

    // Driving away from where the route goes.
    g_line_n = 2, g_line[0] = {0, 0}, g_line[1] = {400, 0}, g_line_at[0] = 0, g_line_at[1] = 400, g_line_whole = false, g_turn_n = 0;
    talk = {};
    talk.route = 7;
    int warned = 0;
    float at = 0.0f;
    for (int i = 0; i < 90; ++i, now += 66) {
        const Words words = choose_words(talk, {{300.0f - 10.0f * 0.066f * i, 0, 0}, 300.0f - 10.0f * 0.066f * i, 0.0f, 10.0f, 7, false, false, now});
        warned += words.clip == kClipWrongWay;
        if (words.clip == kClipWrongWay)
            at = 0.066f * i;
    }
    expect(warned == 1 && at > 2.9f && at < 4.0f, "the wrong way for three seconds: said once");

    // The game takes the waypoint away before the end is in reach.
    talk = {};
    talk.route = 7, talk.left = 60.0f, talk.left_at = now;
    expect(route_gone(talk, now + 600, false).clip == kClipArrived && route_gone(talk, now + 700, false).clip < 0, "the route gone near its end: arrived, once");
    talk = {};
    talk.route = 7, talk.left = 500.0f, talk.left_at = now;
    expect(route_gone(talk, now + 600, false).clip < 0, "the waypoint removed far from it: nothing");
    expect(clip_then(kActUTurn) == kClipCount - 1, "the clips' numbers end where the count does");
}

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

    test_talk();

    std::printf(g_failed ? "%d check(s) failed\n" : "arrows: all checks passed\n", g_failed);
    return g_failed ? 1 : 0;
}
