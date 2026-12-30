// x3GPS's own planning of the waypoint's route: past the stops the player set, round the areas the police
// watch. Not a header: x3gps.cpp includes this inside its namespace, after its natives.
//
// Built on GPS-Tools by Broekmans (MIT, https://github.com/Broekmans/GPS-Tools, version 1.5.2, licence in
// vendor/gps-tools): the search itself (router.h, used as it is), where the title keeps its road graph and
// its answer, and how a route that comes back past the player or past its own end is kept whole.
//
// The title searches a graph of road junctions and leaves its answer as one label per junction, from which
// it makes the route's points. Its search is let finish; then, for the player's own waypoint alone and only
// when there is something to plan for, ours runs over the same graph and its answer takes the labels' place.
// Anything unexpected leaves the labels as they are, which is the title's own route. The title's rules
// (one-way roads, highways, metres or seconds) are asked of the title, so x3GPS's settings hold here too.

#ifndef GAMEAPI // the calling convention of the title's code: the compiler's own, but for a test built elsewhere
#define GAMEAPI
#endif

template <class T> T rd(const void* from, std::size_t offset = 0)
{
    T value;
    std::memcpy(&value, static_cast<const std::uint8_t*>(from) + offset, sizeof value);
    return value;
}
std::uint8_t* title(std::uint32_t rva) { return reinterpret_cast<std::uint8_t*>(g_base + rva); }
template <class T> T title_value(std::uint32_t rva) { return rd<T>(title(rva)); }
template <class R, class... A> R title_call(std::uint32_t rva, A... args)
{
    return reinterpret_cast<R(GAMEAPI*)(A...)>(g_base + rva)(args...);
}

struct Locked {
    explicit Locked(SRWLOCK& lock) : at(lock) { AcquireSRWLockExclusive(&at); }
    ~Locked() { ReleaseSRWLockExclusive(&at); }
    Locked(const Locked&) = delete;
    Locked& operator=(const Locked&) = delete;
    SRWLOCK& at;
};

// Runs `what` under a guard: false when it faulted.
bool safely(void (*what)())
{
    __try {
        what();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

constexpr std::uint32_t kSearchRva = 0x531C4A0,   // void(): the junction search
                        kSeedCallRva = 0x531C688, // its call of the next one
                        kSeedRva = 0x5D8060,      // bool(graph, parameters, filter)
                        kAllowedRva = 0x531D860,  // bool(filter, from, to, link)
                        kCostRva = 0x8D7ABB8,     // u32 (*)(cost so far, to, link, filter)
                        kParametersRva = 0x8D7AB88, // the request being searched
                        kLabelsRva = 0x8D7ABE0,   // two copies of kLabelMost labels
                        kRoadsRva = 0xA9E88C0,    // +0xC30 the regions, +0xB4F0 the junction graph
                        kHandOverRva = 0x2948150, // void* (GPS task): its request goes to the search
                        kManagerRva = 0x7BC7E88,  // the GPS manager: +0x30 its slots
                        kMissionRva = 0x9E40E38;  // a byte, set by MISC::SET_MISSION_FLAG
constexpr std::uint32_t kLabelMost = 65000, kRegionMost = 0x12BF, kSlotBytes = 0x2FB90, kSlotKind = 0x2F990;
constexpr int kSlotCount = 4;
constexpr std::size_t kRegionsAtOnce = 200; // the title loads no more of them for a route
constexpr std::uint8_t kPushes[8] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54}; // how the search and the seed begin

constexpr std::size_t kStopMost = 8;    // the search has a bit for each
constexpr float kLongest = 2.5f;        // times the shortest route: no detour round the police is longer
constexpr float kLongestStraight = 1.6f; // nor than this many times the straight line, when that is less
constexpr float kPoliceCost = 250.0f;   // for a metre inside an area, in the title's units: 23 m through town
constexpr float kPoliceCostMetres = 23.0f; // the same where the title plans by metres
constexpr float kPoliceRoom = 2.5f;     // how much longer a route may get for each metre inside
constexpr std::uint64_t kPlanMs = 1500; // the search runs inside the title's own, so it is given up after this

struct Place {
    Point at;
    std::uint32_t icon = 0; // the map icon of the game's it is on, 0 for none
};
struct Stop {
    std::uint32_t handle = 0; // its icon on the map
    Point at;
    bool on_icon = false;     // that icon is the game's own, not a pin of ours
    int number = 0;           // its colour's
    float road = 0.0f;        // how far it lies from the road that passes it
    float closest = 1e9f;     // the nearest the player has come to it
    bool away = false;        // the player has been away from it since it was set
};

// Shared by the search's thread, the map's and the tick's. Never held while calling the title.
SRWLOCK g_route_lock = SRWLOCK_INIT;
std::vector<Stop> g_stops;             // in the order they are driven, the waypoint after them
std::vector<fc::HeatArea> g_police;    // the areas to go round
std::atomic<std::uint32_t> g_route_version{1}, g_planned_version{1}; // of the stops and areas, and of those last planned with
std::atomic<std::uint64_t> g_route_changed{0};
std::atomic<bool> g_route_ours{false};      // the waypoint's route is x3GPS's own, not the title's
std::atomic<bool> g_route_left{false};      // the last one was left alone: a mission or a script was at work
std::atomic<bool> g_route_partial{false};   // it leaves the last stops out: the title could not draw them all
std::atomic<bool> g_passes_end{false};      // it goes past the waypoint on its way to a stop
std::atomic<bool> g_police_fresh{false};    // the areas changed since a route was last planned
std::atomic<bool> g_police_mattered{false}; // an area lies near enough to have changed it
bool g_route_works = false;                 // the hooks are in
std::atomic<bool> g_route_dead{false};      // the planning faulted: the title's routes from then on

// Has the waypoint's route planned again with what is there now.
void route_changed()
{
    g_route_changed = GetTickCount64();
    ++g_route_version;
}

// Something for the search to work out over the roads, and its answer.
enum class Ask { None, Nearest, Along, Order };
struct Question {
    Ask what = Ask::None;
    std::vector<Place> choices, route; // the places to choose from; the route as it was, its end last
    std::uint32_t version = 0;         // of the route when it was asked
    std::uint64_t at = 0;
    bool answered = false;
    int which = 0;          // the choice
    std::size_t before = 0; // which place of the route it comes before
    std::vector<int> order; // from 1, over `route`
} g_question; // under g_route_lock

// --- the title's roads ---

bool peek(const void* from, void* to, std::size_t count) // false, not a fault, when the memory was given back
{
    SIZE_T got = 0;
    return from && ReadProcessMemory(GetCurrentProcess(), from, to, count, &got) && got == count;
}

// The road nodes and links of the regions a search needs, copied once: the title may give a region back
// while the search runs. A node is 0x34 bytes, a link 0x20.
struct Roads {
    struct Region {
        bool tried = false;
        std::vector<std::uint8_t> nodes, links;
    };
    const std::uint8_t* roads = nullptr;
    std::vector<Region> regions;
    void begin()
    {
        roads = title_value<const std::uint8_t*>(kRoadsRva);
        regions.clear();
        regions.resize(kRegionMost + 1);
    }
    const std::uint8_t* node(std::uint32_t id, const Region** region)
    {
        const std::uint32_t r = id & 0xFFFF;
        if (r > kRegionMost || !roads || regions.empty())
            return nullptr;
        Region& c = regions[r];
        if (!c.tried) {
            c.tried = true;
            std::uint8_t head[0x18];
            if (!peek(rd<const void*>(roads, 0xC30 + r * 8), head, sizeof head))
                return nullptr;
            c.nodes.resize(std::size_t{rd<std::uint16_t>(head, 8)} * 0x34);
            if (c.nodes.empty() || !peek(rd<const void*>(head), c.nodes.data(), c.nodes.size())) {
                c.nodes.clear();
                return nullptr;
            }
            std::size_t links = 0;
            for (std::size_t i = 0; i < c.nodes.size(); i += 0x34)
                if (const int first = rd<std::int16_t>(&c.nodes[i], 0x26); first >= 0)
                    links = (std::max)(links, static_cast<std::size_t>(first) + c.nodes[i + 0x2C]);
            c.links.resize(links * 0x20);
            if (links && !peek(rd<const void*>(head, 0x10), c.links.data(), c.links.size()))
                c.links.clear();
        }
        *region = &c;
        const std::size_t i = std::size_t{id >> 16} * 0x34;
        return i < c.nodes.size() ? &c.nodes[i] : nullptr;
    }
    static bool link(const Region* r, int i, std::uint32_t& to) // the node link `i` leads to
    {
        if (i < 0 || static_cast<std::size_t>(i) * 0x20 >= r->links.size())
            return false;
        to = rd<std::uint32_t>(&r->links[static_cast<std::size_t>(i) * 0x20], 4);
        return true;
    }
};

struct TitleWorld : fc::World {
    mutable Roads copies;
    std::uint8_t filter[0x18] = {};
    using Cost = std::uint32_t(GAMEAPI*)(std::uint32_t, const fc::Junction*, const fc::Edge*, const void*);
    Cost cost_of = nullptr;

    bool ask(const fc::Junction& from, const fc::Junction& to, const fc::Edge& e)
    {
        return title_call<bool, const void*, const fc::Junction*, const fc::Junction*, const fc::Edge*>(kAllowedRva, filter, &from, &to, &e);
    }
    bool allowed(const fc::Junction& from, const fc::Junction& to, const fc::Edge& e, bool lenient) override
    {
        if (ask(from, to, e) || (opened(to) && ask(to, to, e)))
            return true;
        // At real junctions the title's search looks one link further and only checks the lanes here.
        if (!lenient || (filter[0] & 2) || !(to.edgeCount >= 3 || (to.flagsC & 0x10)))
            return false;
        if (!(filter[0] & 8))
            return true;
        if ((filter[0] & 4) && ((e.flags & 1) || ((from.flags30 | to.flags30) & 0x800000)))
            return true;
        return e.lanesA != 0;
    }
    bool passable(const fc::Junction& to, const fc::Edge& e) override { return ask(to, to, e); } // the rule for small roads compares both ends
    std::uint32_t cost(const fc::Junction& to, const fc::Edge& e) override { return (std::min)(cost_of(0, &to, &e, filter), 0x1000000u); }
    fc::Dir direction(std::uint32_t, std::uint32_t) override { return {1.0f, 0.0f}; } // only corners ask, and here they cost nothing
    // The road's nodes up to the next junction, where that part of the map is loaded.
    bool shape(std::uint32_t junction, std::uint32_t i, std::vector<fc::Dir>& out) override
    {
        const fc::Junction& j = junctions[junction];
        const fc::Edge& e = edges[j.firstEdge + i];
        const fc::Junction& to = junctions[e.target >> 16];
        const Roads::Region* region = nullptr;
        const std::uint8_t* n = copies.node(j.node, &region);
        out.clear();
        if (!n || i >= n[0x2C] || std::hypot(rd<float>(n) - j.x, rd<float>(n, 4) - j.y) > 5.0f)
            return false;
        std::uint32_t before = j.node;
        int link = rd<std::int16_t>(n, 0x26) + static_cast<int>(i);
        float done = 0.0f;
        out.push_back({j.x, j.y});
        for (int hop = 0; hop < 400; ++hop) {
            std::uint32_t next = 0, back = 0;
            if (!Roads::link(region, link, next))
                return false;
            const Roads::Region* next_region = nullptr;
            const std::uint8_t* at = copies.node(next, &next_region);
            if (!at)
                return false;
            const fc::Dir p{rd<float>(at), rd<float>(at, 4)};
            const float length = std::hypot(p.x - out.back().x, p.y - out.back().y);
            if (next == to.node || std::hypot(p.x - to.x, p.y - to.y) < 2.0f) {
                out.push_back({to.x, to.y});
                return true;
            }
            if (done + length > static_cast<float>(e.length) + 20.0f) { // the request's own start or end lies on this road
                const fc::Dir last = out.back();
                out.push_back({to.x, to.y});
                return std::hypot(to.x - last.x, to.y - last.y) < length + 20.0f;
            }
            done += length;
            out.push_back(p);
            if (at[0x2C] != 2)
                return false;
            const int first = rd<std::int16_t>(at, 0x26);
            if (!Roads::link(next_region, first, back))
                return false;
            link = back == before ? first + 1 : first;
            before = next;
            region = next_region;
        }
        return false;
    }
    bool load()
    {
        copies.begin();
        heat.clear();
        open.clear();
        const std::uint8_t* graph = copies.roads ? rd<const std::uint8_t*>(copies.roads, 0xB4F0) : nullptr;
        const std::uint8_t* j = graph ? rd<const std::uint8_t*>(graph) : nullptr;
        const std::uint8_t* e = graph ? rd<const std::uint8_t*>(graph, 8) : nullptr;
        if (!j || !e)
            return false;
        junctionCount = rd<std::uint32_t>(j, 4), junctions = rd<const fc::Junction*>(j, 8);
        edgeCount = rd<std::uint32_t>(e, 4), edges = rd<const fc::Edge*>(e, 8);
        cost_of = title_value<Cost>(kCostRva);
        return junctions && edges && cost_of && junctionCount >= 3 && junctionCount <= kLabelMost && edgeCount && edgeCount <= 1000000;
    }
} g_world;
fc::Router g_router;

// --- whose request it is ---
//
// The search does not know who asked. The GPS's task hands its request over a moment before, when the slot
// it is for is known, so the request is known again by its exact start and end.

struct Trip {
    bool used = false, own = false; // own: the player's waypoint
    float from[3] = {}, to[3] = {};
    bool is(const std::uint8_t* request) const { return used && !std::memcmp(from, request, 12) && !std::memcmp(to, request + 0x10, 12); }
} g_trips[kSlotCount];
SRWLOCK g_trip_lock = SRWLOCK_INIT;
// Read by the code written in install_route, so plain pointers.
std::atomic<const std::uint8_t*> g_whole_task{nullptr}; // the task of a route of ours past stops: it is not cut short
std::atomic<const std::uint8_t*> g_own_task{nullptr}, g_our_request{nullptr};
static_assert(sizeof g_whole_task == 8);

std::uint8_t* gps_slot(int slot)
{
    const auto* manager = title_value<const std::uint8_t*>(kManagerRva);
    auto* first = manager ? rd<std::uint8_t*>(manager, 0x30) : nullptr;
    return first ? first + static_cast<std::size_t>(slot) * kSlotBytes : nullptr;
}

// Whether a mission or a script is at work with routes of its own: the player's is then left alone. Slot 3
// is x3GPS's own, for its trials.
bool scripted()
{
    if (*title(kMissionRva))
        return true;
    for (int slot = 1; slot < kTrialSlot; ++slot)
        if (const std::uint8_t* s = gps_slot(slot); !s || s[kSlotKind])
            return true;
    return false;
}

void note_task(const std::uint8_t* task)
{
    const auto* context = rd<const std::uint8_t*>(task, 8);
    const auto* holder = context ? rd<const std::uint8_t*>(context, 0x58) : nullptr;
    const auto* its = holder ? rd<const std::uint8_t*>(holder, 8) : nullptr;
    int slot = 0;
    while (slot < kSlotCount && (!its || gps_slot(slot) != its))
        ++slot;
    if (slot == kSlotCount)
        return;
    Trip t;
    t.used = true;
    std::memcpy(t.from, task + 0x210, 12);
    std::memcpy(t.to, task + 0x220, 12);
    t.own = slot == kWaypointSlot && its[kSlotKind] == kBlipKind;
    if (t.own || g_whole_task == task)
        g_whole_task = nullptr;
    if (t.own)
        g_own_task = task;
    const Locked hold(g_trip_lock);
    if (t.own) // the route aimed where a trial went is the same trip: this one counts now
        for (Trip& other : g_trips)
            if (other.is(task + 0x210))
                other.used = false;
    g_trips[slot] = t;
}

bool own_request(const std::uint8_t* request)
{
    const Locked hold(g_trip_lock);
    for (int slot = 1; slot < kSlotCount; ++slot)
        if (g_trips[slot].is(request))
            return false;
    return g_trips[kWaypointSlot].own && g_trips[kWaypointSlot].is(request);
}

// How the GPS fills its request in: traffic asks differently.
bool gps_request(const std::uint8_t* p) { return rd<std::uint32_t>(p, 0x28) == 0xA00 && p[0x8A] == 1 && p[0x8B] == 1 && p[0x8C] == 1; }

// --- planning ---

std::size_t regions_of(const fc::Route& r)
{
    std::vector<std::uint16_t> seen;
    for (const fc::Step& s : r.steps) {
        const auto id = static_cast<std::uint16_t>(g_world.junctions[s.junction].node);
        if (std::find(seen.begin(), seen.end(), id) == seen.end())
            seen.push_back(id);
    }
    return seen.size() + 1;
}
bool fits(const fc::Route& r) { return fc::Router::writable(r) && regions_of(r) <= kRegionsAtOnce; }

float straight_past(const float from[2], const std::vector<Stop>& stops, const float to[2])
{
    float length = 0.0f, x = from[0], y = from[1];
    for (const Stop& s : stops) {
        length += std::hypot(s.at.x - x, s.at.y - y);
        x = s.at.x, y = s.at.y;
    }
    return length + std::hypot(to[0] - x, to[1] - y);
}

// The route `best` changed for one that goes round the police, where there is one that is not much longer.
void round_police(const fc::Request& how, float straight, fc::Route& best, fc::Stats& stats)
{
    if (g_world.heat.empty() || stats.heat <= 0.0f)
        return;
    const float limit = (std::min)(stats.length * kLongest, (std::max)(stats.length * 1.1f, straight * kLongestStraight)) + 200.0f
        + stats.heat * kPoliceRoom;
    fc::Route other;
    fc::Stats is;
    if (!g_router.plan(g_world, how, stats, static_cast<std::uint32_t>(limit), fits, other, is)) {
        best = other;
        stats = is;
    }
}

// The route past all the stops, in their order. Null when there is one, else why not. A stop no road leads to
// is left out of `stops`, and so are the last ones when the title could not draw them all.
const char* past_stops(fc::Request how, std::vector<Stop>& stops, const float from[2], const float to[2], fc::Route& best, fc::Stats& stats)
{
    using fc::Router;
    const std::uint64_t until = GetTickCount64() + kPlanMs;
    std::vector<std::uint8_t> on, via;
    for (;;) {
        if (stops.empty())
            return "no stop is near a road";
        const std::size_t n = stops.size();
        how.ordered = how.passGoal = true;
        how.viaAll = static_cast<std::uint8_t>(n);
        g_world.open.clear();
        Router::connect(g_world, how.start, how.goal, how.lenient, on);
        { // a stop on a small road, or the player on one: the route has to come out of there again
            std::vector<std::uint8_t> main;
            std::vector<std::uint32_t> minor;
            Router::mainRoads(g_world, how.start, how.lenient, main);
            if (main[how.start] != 3)
                minor.push_back(how.start);
            for (const Stop& s : stops) {
                std::uint32_t ends[2] = {};
                const float any = Router::nearestRoad(g_world, s.at.x, s.at.y, ends);
                const float wide = Router::mark(g_world, s.at.x, s.at.y, 0.0f, how.lenient, 1, main, via);
                if (any >= 0.0f && (wide < 0.0f || any + 20.0f < wide))
                    minor.insert(minor.end(), {ends[0], ends[1]});
            }
            for (std::uint32_t j : minor)
                Router::openUp(g_world, main, j);
            if (!minor.empty())
                Router::connect(g_world, how.start, how.goal, how.lenient, on);
        }
        const char* why = "no road leads past the stops";
        std::size_t lost = n; // a stop with no road near it
        for (float margin : {20.0f, 150.0f}) {
            if (margin > 20.0f && n > 1)
                margin = 40.0f; // rather the last stops later than a route that misses them all
            via.assign(g_world.edgeCount, 0);
            float places[kStopMost][2];
            for (std::size_t i = 0; i < n && lost == n; ++i) {
                const float d = Router::mark(g_world, stops[i].at.x, stops[i].at.y, margin, how.lenient, static_cast<std::uint8_t>(1u << i), on, via);
                if (d < 0.0f || d > 600.0f)
                    lost = i;
                stops[i].road = d;
                places[i][0] = stops[i].at.x, places[i][1] = stops[i].at.y;
            }
            if (lost < n)
                break;
            how.places = places;
            how.via = via.data();
            fc::Request plain = how; // the police come after: how much further is too far is told by the way without them
            plain.heatCost = 0.0f;
            // Turning round at every stop first. There and back may use a junction too often: then at all
            // but one of them, the one that makes the shortest route, then at none.
            const auto every = static_cast<std::uint8_t>((1u << n) - 1);
            for (int go = 0; go < 3; ++go) {
                fc::Route found;
                std::uint8_t turns = go ? std::uint8_t{0} : every;
                if (go == 1) {
                    std::uint32_t least = ~0u;
                    for (std::size_t i = 0; i < n && n > 1; ++i) {
                        fc::Route t;
                        plain.turns = static_cast<std::uint8_t>(every & ~(1u << i));
                        if (GetTickCount64() > until)
                            return "the search took too long";
                        if (!g_router.find(g_world, plain, t) || !fits(t))
                            continue;
                        if (const std::uint32_t length = g_router.measure(g_world, t).length; length < least) {
                            least = length;
                            turns = plain.turns;
                            found = t;
                        }
                    }
                } else {
                    plain.turns = turns;
                    if (GetTickCount64() > until)
                        return "the search took too long";
                    if (g_router.find(g_world, plain, found) && !fits(found)) {
                        why = Router::writable(found) ? "the route is too long to load" : "it would use one junction too often";
                        found.steps.clear();
                    }
                }
                if (found.steps.empty())
                    continue;
                best = found;
                stats = g_router.measure(g_world, best);
                how.turns = turns;
                round_police(how, straight_past(from, stops, to), best, stats);
                return nullptr;
            }
            how.places = nullptr;
            how.via = nullptr;
        }
        if (lost < n) {
            stops.erase(stops.begin() + static_cast<std::ptrdiff_t>(lost));
            continue;
        }
        if (n < 2)
            return why;
        stops.resize(n - (n + 3) / 4); // the last ones wait until some of these are passed
        g_route_partial = true;
    }
}

void answer(const float from[2])
{
    Question q;
    {
        const Locked hold(g_route_lock);
        if (g_question.what == Ask::None || g_question.answered)
            return;
        q = g_question;
    }
    std::vector<fc::Dir> places{{from[0], from[1]}};
    if (q.what != Ask::Nearest)
        for (const Place& p : q.route)
            places.push_back({p.at.x, p.at.y});
    for (const Place& p : q.choices)
        places.push_back({p.at.x, p.at.y});
    const auto roads = fc::Router::roadLengths(g_world, places, q.what == Ask::Nearest ? 1 : SIZE_MAX);
    if (q.what == Ask::Nearest) {
        for (int i = 1; i < static_cast<int>(q.choices.size()); ++i)
            if (roads[0][static_cast<std::size_t>(i) + 1] < roads[0][static_cast<std::size_t>(q.which) + 1] - 50.0f)
                q.which = i;
    } else if (q.what == Ask::Along) {
        if (const Detour d = leastDetour(roads, q.route.size()); d.which >= 0)
            q.which = d.which, q.before = d.before;
    } else {
        q.order = fc::Router::shortestOrder(roads, true);
    }
    const Locked hold(g_route_lock);
    if (g_question.at != q.at || g_question.what != q.what)
        return;
    g_question.which = q.which, g_question.before = q.before, g_question.order = q.order;
    g_question.answered = true;
}

// After the title's search: the answer changed for ours, when it is the waypoint's and there is a reason to.
std::uint8_t g_filter[0x18];
bool g_have_filter = false;
void plan_route()
{
    const auto* p = title_value<const std::uint8_t*>(kParametersRva);
    if (!p || !g_have_filter || !gps_request(p) || p[0x30] != 1 || !own_request(p))
        return;
    g_route_ours = g_passes_end = g_route_partial = g_police_mattered = false;
    std::vector<Stop> stops;
    std::vector<fc::HeatArea> police;
    bool asked = false;
    {
        const Locked hold(g_route_lock);
        g_planned_version = g_route_version.load();
        stops = g_stops;
        police = g_police;
        g_police_fresh = false;
        asked = g_question.what != Ask::None && !g_question.answered;
    }
    if (stops.empty() && police.empty() && !asked)
        return;
    g_route_left = scripted();
    if (g_wheel == Wheel::Other || g_route_left)
        return;
    std::memcpy(g_world.filter, g_filter, sizeof g_filter);
    if (!g_world.load())
        return;

    const std::uint64_t began = GetTickCount64();
    const float from[2] = {rd<float>(p), rd<float>(p, 4)}, to[2] = {rd<float>(p, 0x10), rd<float>(p, 0x14)};
    if (asked)
        answer(from);
    fc::Request how{};
    how.start = rd<std::uint16_t>(p, 0x22), how.goal = rd<std::uint16_t>(p, 0x26);
    how.firstEdge = p[0x64], how.firstEdgePenalty = rd<std::uint32_t>(p, 0x68);
    how.lastEdgeCount = rd<std::uint32_t>(p, 0x70), how.lastEdges = p + 0x74, how.lastEdgePenalty = rd<std::uint32_t>(p, 0x84);
    if (how.lastEdgeCount > 16)
        return;
    how.bannedTurnsAreHard = (g_world.filter[0] & 0x10) != 0;
    auto* labels = reinterpret_cast<fc::Label*>(title(kLabelsRva));
    fc::Route game, best;
    if (!g_router.fromLabels(g_world, labels, labels + kLabelMost, how.start, how.goal, game)) {
        log("route: the game's answer could not be read, left as it is");
        return;
    }
    fc::heatMetres(g_world, police);
    how.heatCost = police.empty() ? 0.0f : rd<std::uint32_t>(p, 0x2C) ? kPoliceCost : kPoliceCostMetres; // +0x2C: 0 is by metres
    // The title's own route breaks the strict rules where it used the lenient ones: then so does ours.
    for (std::size_t n = 0; n < game.steps.size() && !how.lenient; ++n) {
        const fc::Junction& j = g_world.junctions[game.steps[n].junction];
        const fc::Edge& e = g_world.edges[j.firstEdge + game.steps[n].edge];
        const fc::Junction& next = g_world.junctions[e.target >> 16];
        if (const int back = fc::Router::reverseEdge(g_world, game.steps[n].junction, e, e.target >> 16); back >= 0)
            how.lenient = !g_world.allowed(next, j, g_world.edges[next.firstEdge + static_cast<std::uint32_t>(back)], false);
    }

    // A stop the player is at already is passed.
    while (!stops.empty() && std::hypot(stops[0].at.x - from[0], stops[0].at.y - from[1]) < 40.0f)
        stops.erase(stops.begin());
    const fc::Stats plain = g_router.measure(g_world, game);
    fc::Stats stats = plain;
    bool changed = false;
    const std::size_t wanted = stops.size();
    if (!stops.empty()) {
        if (const char* why = past_stops(how, stops, from, to, best, stats)) {
            log("route: not past the stops: %s", why);
            stops.clear();
        } else {
            changed = true;
        }
    }
    if (!changed) {
        best = game;
        stats = plain;
        round_police(how, straight_past(from, {}, to), best, stats);
        changed = stats.heat < plain.heat;
    }
    if (changed && !g_router.toLabels(best, labels, labels + kLabelMost)) {
        log("route: the title cannot hold it, its own stays");
        return;
    }
    if (!police.empty()) {
        float low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f};
        for (const fc::Route* r : {&game, &best})
            for (const fc::Step& s : r->steps) {
                const fc::Junction& j = g_world.junctions[s.junction];
                low[0] = (std::min)(low[0], j.x), low[1] = (std::min)(low[1], j.y);
                high[0] = (std::max)(high[0], j.x), high[1] = (std::max)(high[1], j.y);
            }
        g_police_mattered = std::any_of(police.begin(), police.end(), [&](const fc::HeatArea& a) {
            return a.low[0] < high[0] + 300.0f && a.high[0] > low[0] - 300.0f && a.low[1] < high[1] + 300.0f && a.high[1] > low[1] - 300.0f;
        });
    }
    if (!changed)
        return;
    if (!stops.empty()) {
        g_whole_task = g_own_task.load();
        const bool through = std::any_of(best.steps.begin(), best.steps.end(), [&](const fc::Step& s) { return s.junction == how.goal; });
        g_passes_end = through || fc::Router::passes(g_world, best, to[0], to[1], 45.0f, 150.0f, {stops[0].at.x, stops[0].at.y});
        const Locked hold(g_route_lock);
        for (Stop& s : g_stops)
            for (const Stop& used : stops)
                if (used.handle == s.handle)
                    s.road = used.road;
    }
    g_our_request = p;
    g_route_ours = true;
    log("route: %u m past %zu of %zu stops instead of %u m, %.0f m of it watched by the police instead of %.0f m (%llu ms)", stats.length, stops.size(),
        wanted, plain.length, stats.heat, plain.heat, static_cast<unsigned long long>(GetTickCount64() - began));
}

// --- the title's code this goes into ---

using VoidCall = void(GAMEAPI*)();
VoidCall g_search = nullptr;
std::atomic_flag g_searching = ATOMIC_FLAG_INIT;
void GAMEAPI search_hook()
{
    while (!g_search) // called between the patch and the store of what it returned
        _mm_pause();
    const bool mine = !g_searching.test_and_set();
    if (mine)
        g_have_filter = false, g_our_request = nullptr;
    g_search();
    if (!mine)
        return;
    if (!g_route_dead && !safely(&plan_route)) {
        g_route_dead = true;
        g_route_ours = false;
        log("route: the planning faulted: no stops and no way round the police until the game restarts");
    }
    g_searching.clear();
}
bool GAMEAPI seed_hook(void* graph, void* parameters, void* filter) // only to see the filter the search made
{
    std::memcpy(g_filter, filter, sizeof g_filter);
    g_have_filter = true;
    return title_call<bool, void*, void*, void*>(kSeedRva, graph, parameters, filter);
}
using HandOver = void*(GAMEAPI*)(std::uint8_t*);
HandOver g_hand_over = nullptr;
void* GAMEAPI hand_over_hook(std::uint8_t* task)
{
    while (!g_hand_over)
        _mm_pause();
    note_task(task);
    return g_hand_over(task);
}

// Once a route is found the GPS's task looks for its first point further on in it and drops all before that:
// a route that comes back past the player would lose its stops. For a route of ours that step is left out.
constexpr std::uint32_t kLoopCutRva = 0x29481C8, kLoopCutEndRva = 0x2948202;
constexpr std::uint8_t kLoopCut[20] = {0x41, 0x83, 0xF8, 2, 0x7C, 0x34, 0x44, 0x8B, 0x0A, 0xB9, 1, 0, 0, 0, 0x44, 0x3B, 0x0C, 0x8A, 0x74, 0x24};
// Then it ends the route at the point nearest the destination, wherever in the route that is. For ours only the
// last bit of road is looked at, where the line may run past the destination.
constexpr std::uint32_t kEndCutRva = 0x2948AC8, kEndCutDoneRva = 0x2948B67, kEndBesideRva = 0x2948BB0;
constexpr std::uint8_t kEndCut[16] = {0xFF, 0x48, 0x8B, 0x54, 0x24, 0x48, 0x41, 0x83, 0xFE, 3, 0x0F, 0x8C, 0x8F, 0, 0, 0};
constexpr std::uint8_t kEndCutDone[6] = {0xC5, 0xF8, 0x28, 0x74, 0x24, 0x70}, kEndBeside[8] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC};
void GAMEAPI cut_end(const float* to, std::uint8_t* route)
{
    const int n = rd<int>(route);
    if (n < 3)
        return;
    const float* p = reinterpret_cast<const float*>(route + 0x90);
    auto off = [&](int i) { return std::hypot(p[i * 4] - to[0], p[i * 4 + 1] - to[1], p[i * 4 + 2] - to[2]); };
    float best = off(n - 1);
    int keep = n;
    for (int i = n - 1; i > 0; --i) {
        const float d = off(i);
        if (d > best + 20.0f)
            break; // the road leads away from the end again: what comes before is the way there
        if (d < best && title_call<float, const float*, const float*, const float*>(kEndBesideRva, p + (i - 1) * 4, p + i * 4, to) != 0.0f) {
            best = d;
            keep = i + 1;
        }
    }
    std::memcpy(route, &keep, 4);
}

// The title writes a route out as road points, 2560 at most: a longer one stops on the way. Ours goes to a larger
// place first, and points are left out on straight roads until it fits. (request +0x28: the room. result: +0
// the points, +0xC their number.) x3GPS reads no route of 2560 points either, hence one less.
constexpr std::uint32_t kPointsCallRva = 0x1435C69, kPointsRva = 0x35E8490, kPointsMost = 16384, kPointsRoom = 2559;
constexpr std::uint8_t kPointsCall[19] = {0x48, 0x89, 0xF1, 0x48, 0x89, 0xFA, 0xE8, 0x22, 0x28, 0x1B, 0x02, 0x8A, 0x47, 0x08, 0xE9, 0xB2, 0, 0, 0};
constexpr std::uint8_t kPoints[19] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x38, 1, 0, 0};
void GAMEAPI points_hook(std::uint8_t* request, std::uint8_t* result)
{
    auto* own = rd<std::uint32_t*>(result);
    const auto given = rd<std::uint32_t>(request, 0x28);
    if (g_our_request != request || !own || !gps_request(request)) {
        title_call<void, std::uint8_t*, std::uint8_t*>(kPointsRva, request, result);
        return;
    }
    g_our_request = nullptr;
    std::vector<std::uint32_t> all(kPointsMost + 64);
    std::uint32_t* const more = all.data();
    std::memcpy(result, &more, 8);
    std::memcpy(request + 0x28, &kPointsMost, 4);
    title_call<void, std::uint8_t*, std::uint8_t*>(kPointsRva, request, result);
    std::memcpy(result, &own, 8);
    std::memcpy(request + 0x28, &given, 4);
    const std::uint32_t room = (std::min)(given, kPointsRoom), n = (std::min)(rd<std::uint32_t>(result, 0xC), kPointsMost);
    if (n <= room) {
        std::memcpy(own, more, std::size_t{n} * 4);
        return;
    }
    std::vector<fc::Router::RoadPoint> points(n);
    Roads copies; // its own: another search may be using the world's
    copies.begin();
    for (std::uint32_t i = 0; i < n; ++i) {
        const Roads::Region* region = nullptr;
        const std::uint8_t* q = copies.node(more[i], &region);
        if (!q) {
            points[i] = {0.0f, 0.0f, 0.0f, false, false};
            continue;
        }
        const auto flags = rd<std::uint32_t>(q, 0xC); // 0x100 a junction, 0x16 on a curve made from the road before and after
        points[i] = {rd<float>(q), rd<float>(q, 4), rd<float>(q, 8), q[0x2C] == 2 && !(flags & 0x100) && i >= 30 && i + 30 < n, !(flags & 0x16)};
    }
    const std::vector<std::uint32_t> keep = fc::Router::thin(points, room);
    const std::uint32_t kept = (std::min)(static_cast<std::uint32_t>(keep.size()), room);
    for (std::uint32_t i = 0; i < kept; ++i)
        own[i] = more[keep[i]];
    std::memcpy(result + 0xC, &kept, 4);
    log("route: %u road points, %u kept%s", n, kept, keep.size() > room ? ": it stops on the way" : "");
}

constexpr std::uint64_t fnv(const std::uint8_t* bytes, std::size_t count)
{
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    for (std::size_t i = 0; i < count; ++i)
        hash = (hash ^ bytes[i]) * 0x100000001b3ULL;
    return hash;
}
// Whether the title's code at `rva` is what this was written for; the log has it when it is not.
bool is_code(std::uint32_t rva, const void* bytes, std::size_t count)
{
    const std::uint8_t* is = title(rva);
    if (!std::memcmp(is, bytes, count))
        return true;
    const auto* want = static_cast<const std::uint8_t*>(bytes);
    const std::size_t i = static_cast<std::size_t>(std::mismatch(is, is + count, want).first - is);
    log("the game's code at %x is not as expected: %02x and not %02x at byte %zu of %zu", rva, is[i], want[i], i, count);
    return false;
}
// The same for the start of a function that is only called. A runner or another mod may have put its own hook
// there: calling through it is fine.
bool is_function(std::uint32_t rva, const void* bytes, std::size_t count)
{
    const std::uint8_t* is = title(rva);
    return is[0] == 0xE9 || (is[0] == 0xFF && is[1] == 0x25) || is_code(rva, bytes, count);
}

void far_jump(std::uint8_t*& to, const void* target) // jmp [rip+0]
{
    const std::uint8_t op[6] = {0xFF, 0x25, 0, 0, 0, 0};
    std::memcpy(to, op, 6);
    std::memcpy(to + 6, &target, 8);
    to += 14;
}

// Points the call at `rva`, now of `callee`, at `hook`. False when it is another call.
bool patch_call(std::uint32_t rva, std::uint32_t callee, void* hook)
{
    std::uint8_t* call = title(rva);
    if (call[0] != 0xE8 || call + 5 + rd<std::int32_t>(call, 1) != title(callee))
        return false;
    std::uint8_t* stub = native_hook::detail::alloc_near(g_base + rva, 16);
    if (!stub)
        return false;
    std::uint8_t* end = stub;
    far_jump(end, hook);
    const auto distance = static_cast<std::int32_t>(stub - (call + 5));
    return native_hook::detail::write_code(call + 1, reinterpret_cast<const std::uint8_t*>(&distance), 4);
}

// A jump at `rva` to code written here, in place of the `count` bytes there.
bool patch_jump(std::uint32_t rva, std::size_t count, const std::uint8_t* code, std::size_t size)
{
    std::uint8_t* stub = native_hook::detail::alloc_near(g_base + rva, size);
    if (!stub)
        return false;
    std::memcpy(stub, code, size);
    std::uint8_t jump[8] = {0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90};
    const auto distance = static_cast<std::int32_t>(stub - (title(rva) + 5));
    std::memcpy(jump + 1, &distance, 4);
    return native_hook::detail::write_code(title(rva), jump, count);
}

// False when the title's code is not what this was written for, or another mod (GPS-Tools itself) is in it.
bool install_route()
{
    constexpr std::uint8_t kAllowed[7] = {0x56, 0x57, 0x53, 0x45, 0x8B, 0x50, 0x0C};
    constexpr std::uint8_t kHandOver[24] = {0x48, 0x8D, 0x81, 0xB0, 2, 0, 0, 0x48, 0x8D, 0x91, 0x10, 2, 0, 0, 0x41, 0xB8, 4, 0, 0, 0, 0x48, 0x89, 0xC1, 0xE9};
    if (!is_code(kSearchRva, kPushes, 8) || !is_code(kSeedRva, kPushes, 8) || !is_function(kAllowedRva, kAllowed, 7)
        || !is_code(kHandOverRva, kHandOver, sizeof kHandOver) || !is_code(kLoopCutRva, kLoopCut, sizeof kLoopCut)
        || !is_code(kEndCutRva, kEndCut, sizeof kEndCut) || !is_code(kEndCutDoneRva, kEndCutDone, sizeof kEndCutDone)
        || !is_function(kEndBesideRva, kEndBeside, sizeof kEndBeside) || !is_code(kPointsCallRva - 6, kPointsCall, sizeof kPointsCall)
        || !is_function(kPointsRva, kPoints, sizeof kPoints))
        return false;

    std::uint8_t code[96], *end = code; // rsi is the task: a route of ours goes on behind the cut, others to it
    const std::uint8_t loop[] = {0x50, 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0,  // push rax; mov rax, &g_whole_task
                                 0x48, 0x39, 0x30, 0x58, 0x74, 20,          // cmp [rax], rsi; pop rax; je behind the cut
                                 0x41, 0x83, 0xF8, 2, 0x7C, 14};            // the title's own test, which the jump replaced
    const void* whole = &g_whole_task;
    std::memcpy(code, loop, sizeof loop);
    std::memcpy(code + 3, &whole, 8);
    end += sizeof loop;
    far_jump(end, title(kLoopCutRva + 6));
    far_jump(end, title(kLoopCutEndRva));
    if (!patch_jump(kLoopCutRva, 6, code, static_cast<std::size_t>(end - code)))
        return false;

    const std::uint8_t tail[] = {0x48, 0x8B, 0x54, 0x24, 0x48,               // mov rdx, [rsp+48h], which the jump replaced
                                 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0,         // mov rax, &g_whole_task
                                 0x48, 0x8B, 0, 0x48, 0x83, 0xC0, 0x50,      // mov rax, [rax]; add rax, 50h
                                 0x48, 0x39, 0xF0, 0x75, 32,                 // cmp rax, rsi (the task's destination); jne the title's own
                                 0x48, 0x89, 0xF1, 0x4C, 0x89, 0xFA,         // mov rcx, rsi; mov rdx, r15 (the route)
                                 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xD0}; // call cut_end
    const void* cut = reinterpret_cast<const void*>(&cut_end);
    std::memcpy(code, tail, sizeof tail);
    std::memcpy(code + 7, &whole, 8);
    std::memcpy(code + 35, &cut, 8);
    end = code + sizeof tail;
    far_jump(end, title(kEndCutDoneRva));
    far_jump(end, title(kEndCutRva + 6));
    if (!patch_jump(kEndCutRva + 1, 5, code, static_cast<std::size_t>(end - code)))
        return false;

    if (!patch_call(kPointsCallRva, kPointsRva, reinterpret_cast<void*>(&points_hook)) || !patch_call(kSeedCallRva, kSeedRva, reinterpret_cast<void*>(&seed_hook)))
        return false;
    g_hand_over = reinterpret_cast<HandOver>(native_hook::detour(g_base + kHandOverRva, 7, fnv(kHandOver, 7), reinterpret_cast<void*>(&hand_over_hook)));
    g_search = reinterpret_cast<VoidCall>(native_hook::detour(g_base + kSearchRva, 8, fnv(kPushes, 8), reinterpret_cast<void*>(&search_hook)));
    return g_hand_over && g_search;
}
