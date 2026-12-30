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
#include <atomic>
#include <cstddef>
#include <functional>
#include <iterator>
#include <utility>
#include <vector>
#include <string>

#include "voice.hpp"
#include "x3gps.hpp"
void voice_say(int, int, int, int) {}
// About as long as the voices take: a whole call two seconds, one without a distance one.
int voice_clip(int, int clip, short*)
{
    const bool plain = (clip >= kClipCall && clip < kClipCall + 5) || (clip >= kClipLead && clip < kClipLead + 4) || clip >= kClipThen;
    return clip < 0 ? 0 : plain ? 24000 : 48000;
}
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
constexpr std::uint32_t n_player_ped = 0, n_coords = 0, n_in_vehicle = 0, n_has = 0, n_pending = 0;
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
int drive(Talk& talk, const Point* corners, int corner_n, float speed, Said* said, int most, std::int32_t waypoint, std::uint64_t& now, float from = 0.0f)
{
    // The game's routes have a point every few metres: so do these.
    static Point route[600];
    int points = 0;
    for (int i = 0; i + 1 < corner_n; ++i) {
        const Point a = corners[i], b = corners[i + 1];
        const int parts = static_cast<int>(std::ceil(flat(a, b) / 10.0f));
        for (int k = 0; k < parts; ++k)
            route[points++] = {a.x + (b.x - a.x) * k / parts, a.y + (b.y - a.y) * k / parts, 0.0f};
    }
    route[points++] = corners[corner_n - 1];
    int n = 0;
    std::uint64_t quiet_at = 0;
    float total = 0.0f;
    for (int i = 1; i < points; ++i)
        total += flat(route[i - 1], route[i]);
    g_turn_reach = kTalkReach;
    for (float gone = from; gone < total; gone += speed * 0.066f, now += 66) {
        static float at[600];
        at[0] = 0.0f;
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
    expect(is(1, clip_lead(2, kActLeft), clip_then(kActRight), 410, 425), "left in two hundred yards, then right, in one breath");
    expect(is(2, kClipChime, -1, 570, 590), "the chime at the first corner");
    expect(is(3, kClipChime, -1, 620, 640), "the second corner has only its chime");
    expect(is(4, clip_call(2, kActRight), -1, 860, 875), "right in two hundred yards");
    expect(is(5, kClipChime, -1, 1020, 1040), "the chime at the last corner");
    expect(is(6, kClipArrived, -1, 1310, 1335), "arrived");

    talk = {};
    n = drive(talk, route, points, 45.0f, said, 16, 8, now);
    expect(is(1, clip_lead(4, kActLeft), clip_then(kActRight), 220, 250) && is(2, kClipChime, -1, 525, 560), "at speed: called once, from four hundred yards, then the chime");
    expect(n == 7, "at speed: no more is said than in town");
    // However fast, one call and one chime for each turn at the most, and the words out in time.
    const Point junctions[] = {{0, 0}, {800, 0}, {1100, 173}, {2400, 173}, {2400, 700}, {2900, 700}, {2900, 1500}};
    for (const float speed : {5.0f, 12.0f, 20.0f, 25.0f, 30.0f, 40.0f, 50.0f, 60.0f, 80.0f, 100.0f}) {
        talk = {};
        n = drive(talk, junctions, static_cast<int>(std::size(junctions)), speed, said, 16, 20, now);
        int calls = 0, chimes = 0;
        bool in_time = true;
        for (int i = 0; i < n && i < 16; ++i) {
            const int clip = said[i].words.clip;
            chimes += clip == kClipChime;
            if (clip < kClipCall)
                continue;
            ++calls;
            float corner = 0.0f, at = 0.0f;
            for (int k = 1; k < static_cast<int>(std::size(junctions)) && !corner; ++k)
                if ((at += flat(junctions[k - 1], junctions[k])) > said[i].gone && k != 1 && k != 2) // those two are no turns: 30 degrees
                    corner = at;
            in_time = in_time && corner - said[i].gone > speed * (seconds_of(said[i].words) + 1.5f);
        }
        if (calls > 3 || chimes != 3 || !in_time || n > 8)
            std::printf("  at %.0f m/s: %d lines, %d calls, %d chimes%s\n", speed, n, calls, chimes, in_time ? "" : ", too late");
        expect(calls <= 3 && chimes == 3 && in_time && n <= 8, "one call for each turn, out in time, and its chime");
    }
    // A turn that comes up too late for words has the chime alone; a little earlier, the short words.
    const Point corner[] = {{0, 0}, {1000, 0}, {1000, 600}};
    talk = {};
    talk.route = 7;
    n = drive(talk, corner, 3, 40.0f, said, 16, 7, now, 890.0f);
    expect(n >= 1 && is(0, kClipChime, -1, 930, 950), "110 m before a corner at 40 m/s: the chime alone");
    talk = {};
    talk.route = 7;
    n = drive(talk, corner, 3, 40.0f, said, 16, 7, now, 860.0f);
    expect(n >= 2 && is(0, clip_call(0, kActLeft), -1, 855, 865) && is(1, kClipChime, -1, 930, 965), "140 m before it: the short words, then the chime");
    // The route planned anew, its turn some way off where it was: still the same turn.
    const Point shifted[] = {{0, 0}, {1025, 0}, {1025, 600}};
    talk = {};
    talk.route = 7;
    tell(talk, {{1000, 0}, 0.0f, 1}, 170.0f, now);
    n = drive(talk, shifted, 3, 20.0f, said, 16, 8, now, 870.0f);
    expect(n >= 2 && is(0, kClipStart, -1, 865, 875) && is(1, kClipChime, -1, 985, 1005), "a turn called before the route was planned anew is not called again");

    talk = {};
    n = drive(talk, route, points, 15.0f, said, 16, 9, now, 560.0f);
    expect(is(0, kClipStart, -1, 555, 565) && n > 1 && said[1].words.clip != clip_call(2, kActLeft), "a waypoint set just before a turn");

    // A mission's route: the turns only.
    talk = {};
    n = drive(talk, route, points, 15.0f, said, 16, 0, now);
    expect(n == 5 && is(0, clip_lead(2, kActLeft), clip_then(kActRight), 410, 425), "a mission's route: no start and no arrival");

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

// The solid line: strips that join, lie on the route and keep still while the car drives on.
void check_line()
{
    std::vector<Point> route; // 150 m straight, a bend of 90 degrees with a radius of 20 m, 200 m straight, climbing 5 in 100
    for (float s = 0.0f; s < 150.0f; s += 10.0f)
        route.push_back({s, 0.0f, 0.0f});
    for (int i = 0; i <= 9; ++i) {
        const float a = static_cast<float>(i) * 0.1745329f;
        route.push_back({150.0f + 20.0f * std::sin(a), 20.0f - 20.0f * std::cos(a), 0.0f});
    }
    for (float s = 10.0f; s <= 200.0f; s += 10.0f)
        route.push_back({170.0f, 20.0f + s, 0.0f});
    float gone = 0.0f;
    for (std::size_t i = 0; i < route.size(); ++i) {
        gone += i ? flat(route[i], route[i - 1]) : 0.0f;
        route[i].z = gone * 0.05f;
    }
    std::vector<Strip> first;
    for (const float x : {60.0f, 66.0f}) {
        expect(place_road(route, {x, 1.0f, 3.0f}, 0.0f, 1000), "the line is not placed on its route");
        expect(std::fabs(g_road.left - (gone - x)) < 0.5f, "the line's distance to go is wrong");
        for (RoadPoint& a : g_road.list)
            a.asked = 1;
        StripMaker made{g_road.list, g_road.left, road_offset(), kStripMost, {}};
        made.run();
        expect(made.n >= 4 && made.n <= kStripMost, "the line has too few strips, or more than the game has room for");
        for (int i = 0; i < made.n; ++i) {
            const Strip& t = made.out[i];
            for (int k = 0; i && k < 3; ++k)
                expect(std::fabs(t.ends[0][k] - made.out[i - 1].ends[1][k]) < 0.01f, "two strips of the line do not join");
            RoadMarker m;
            if (!pose_strip(t, g_road.left, 1000.0f, 0x123456, 1.0f, m))
                continue;
            expect(m.colour == 0xFF123456, "the line's colour is wrong");
            // The marker's own z axis is its tip: across the road. Its y axis is its back: into the road.
            const float cx = std::cos(m.turn[0]), sx = std::sin(m.turn[0]), cy = std::cos(m.turn[1]), sy = std::sin(m.turn[1]), cz = std::cos(m.turn[2]), sz = std::sin(m.turn[2]);
            auto turned = [&](float vx, float vy, float vz) {
                const float ax = cy * vx + sy * vz, az = -sy * vx + cy * vz, by = cx * vy - sx * az, bz = sx * vy + cx * az;
                return Point{cz * ax - sz * by, sz * ax + cz * by, bz};
            };
            const Point tip = turned(0.0f, 0.0f, 1.0f), back = turned(0.0f, 1.0f, 0.0f);
            const float dx = t.ends[1][0] - t.ends[0][0], dy = t.ends[1][1] - t.ends[0][1], dz = t.ends[1][2] - t.ends[0][2], l = std::hypot(dx, dy, dz);
            expect(std::fabs(tip.x * dx + tip.y * dy + tip.z * dz) / l < 0.01f, "a strip does not run along the road");
            expect(back.z < -0.99f, "a strip does not lie on the road");
            expect((tip.x * -dy + tip.y * dx) * t.side > 0.0f, "a strip bends to the wrong side");
        }
        if (first.empty())
            first.assign(made.out, made.out + made.n);
        else
            expect(std::hypot(first[0].ends[1][0] - made.out[0].ends[1][0], first[0].ends[1][1] - made.out[0].ends[1][1]) < 0.01f, "the line moves as the car drives");
    }
}

// The arrows' strength, and where they lie while a car drives 700 m with one turn: laid as layout() does.
void test_looks()
{
    const ArrowSet before = g_set;
    g_strength = kFull;
    g_set.reach = 200;
    expect(strength_at(20.0f, kFull, true) == 100 && strength_at(200.0f, kFull, true) == 100, "as it comes: every arrow whole");
    g_set.opacity = 50;
    expect(strength_at(20.0f, kFull, true) == 50 && strength_at(20.0f, 0, true) == 0, "half opacity: half strength, and still gone when passed");
    g_set.opacity = 10, g_set.far_fade = true;
    expect(strength_at(200.0f, 1, true) == 1, "the faintest arrow is still told from one that is gone");
    g_set.opacity = 100;
    expect(strength_at(40.0f, kFull, true) == 100 && strength_at(200.0f, kFull, true) == 20 && strength_at(150.0f, kFull, false) == 100, "far arrows fade, floating ones do not");
    for (int m = 10; m < 200; ++m)
        expect(strength_at(static_cast<float>(m), kFull, true) >= strength_at(m + 1.0f, kFull, true), "a nearer arrow is never fainter");

    g_turn_n = 1;
    g_turns[0] = {{}, 400.0f, 1};
    const float spacing = 5.0f, reach = 200.0f;
    for (const int show : {kShowAll, kShowFewer, kShowTurns}) {
        g_set.show = show;
        std::vector<float> lying;
        int straight = 0, turn = 0, late = 0;
        for (float here = 0.0f; here < 500.0f; here += 1.0f) {
            std::erase_if(lying, [&](float at) { return at - here < kGone; });
            const float first = here + kFirst, base = lying.empty() ? first : *std::min_element(lying.begin(), lying.end());
            for (float s = base - std::floor((base - first) / spacing) * spacing; s <= here + reach; s += spacing)
                if (wanted_at(s, spacing, lying.data(), static_cast<int>(lying.size()))) {
                    lying.push_back(s);
                    (s > 400.0f - kNearBefore && s < 400.0f + kNearAfter ? turn : straight)++;
                    late += here > 0.0f && s < here + reach - spacing * kFewer;
                }
        }
        expect(turn >= 14 && turn <= 16, "near the turn the arrows lie a spacing apart");
        expect(!late, "no arrow springs up close to the car");
        expect(show == kShowAll ? straight > 110 : show == kShowFewer ? straight > 25 && straight < 35 : straight == 0, "as many on the straights as asked for");
    }
    g_set = before;
    g_strength = g_turn_n = 0;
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

    test_looks();
    test_talk();
    check_line();

    std::printf(g_failed ? "%d check(s) failed\n" : "arrows: all checks passed\n", g_failed);
    return g_failed ? 1 : 0;
}
