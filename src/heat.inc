// The areas x3GPS's routes go round: those the game draws red on the map after a crime, and the circle the
// police search while the player is wanted and out of sight. Not a header: x3gps.cpp includes this inside
// its namespace, after stops.inc.
//
// Where the game keeps them, and the code that says so, is from GPS-Tools by Broekmans (MIT, see
// vendor/gps-tools). They are read once a second, under the game's own lock, and never written.

constexpr std::uint32_t kRecordsRva = 0x99AB288, kRecordLockRva = 0x92C73E8, kPlayerPedRva = 0xAB56E38, kGameClockRva = 0xAB5CDC0,
                        kLockRva = 0x4B40, kUnlockRva = 0x4D9DAB0, // void (lock): the natives' lock is taken with them too, so other mods hook them
                        kFactionIsRva = 0x2EB220,                  // bool (faction, type, false): type 0 is the police
                        kClockNowRva = 0x5351DC0,                  // u32 (clock, first year)
                        kIncidentsRva = 0xA02CEB8,
                        kSearchCircleRva = 0x74F6A40;              // x, y, z, nothing, radius
constexpr std::uint32_t n_wanted = 0x03E885A0;                     // PLAYER::GET_PLAYER_WANTED_LEVEL, of the player's ped

constexpr Code kRecordCode[] = { // the game's own code for the question whether a place is in such an area
    {0x5475F9C, 11, {0x48, 0x83, 0xEC, 0x58, 0x4C, 0x8B, 0x25, 0xE1, 0x52, 0x53, 0x04}},
    {0x2EB2FC, 8, {0xC5, 0xF8, 0x28, 0x89, 0, 1, 0, 0}},
    {0x51ACC36, 8, {0x83, 0xB9, 0xD0, 0, 0, 0, 0, 0x74}},
    {0x51ACC6E, 6, {0x8B, 0x8E, 0xE8, 0, 0, 0}},
    {0x556B7F4, 4, {0x48, 0x8B, 0x71, 0x18}},
    {0x4EA89E0, 4, {0x0F, 0xB7, 0x71, 0x10}},
    {0x5476002, 7, {0x48, 0x8D, 0x1D, 0xDF, 0x13, 0xE5, 0x03}},
    {0x113F6E1, 7, {0x48, 0x8B, 0x3D, 0x50, 0x77, 0xA1, 0x09}},
    {kFactionIsRva, 16, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x44, 0x89, 0xC3, 0x89, 0xD6, 0xE8, 0x5D}},
    {kClockNowRva, 16, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0xE8, 0x22, 0, 0, 0, 0x48, 0x83}},
};
constexpr Code kSearchCode[] = { // the walk over the incidents, the circle being cleared, and an incident's flag, centre and phase
    {0x6CD23A, 11, {0x48, 0x8B, 0x1D, 0x77, 0xFC, 0x95, 0x09, 0x83, 0x7B, 0x0C, 0}},
    {0x59F224E, 10, {0xC7, 0x05, 0xF8, 0x47, 0xB0, 0x01, 0, 0, 0, 0}},
    {0x59F2258, 8, {0xC5, 0xF8, 0x29, 0x05, 0xE0, 0x47, 0xB0, 0x01}},
    {0x2F4E697, 6, {0x8A, 0x96, 0x6F, 0xB2, 0, 0}},
    {0x2F4E6A2, 8, {0xC5, 0xF8, 0x28, 0x86, 0xD0, 0x2A, 0, 0}},
    {0x2F4DF44, 7, {0x83, 0xB9, 0x2C, 0xB2, 0, 0, 1}},
};
bool g_records_work = false, g_search_works = false, g_heat_dead = false;
std::vector<fc::HeatArea> g_heat_read;

template <std::size_t N> bool all_code(const Code (&codes)[N])
{
    return std::all_of(std::begin(codes), std::end(codes), [](const Code& c) {
        return c.rva == kFactionIsRva || c.rva == kClockNowRva ? is_function(c.rva, c.bytes, c.count) : is_code(c.rva, c.bytes, c.count);
    });
}

void install_heat()
{
    g_records_work = all_code(kRecordCode);
    g_search_works = all_code(kSearchCode);
    if (!g_records_work)
        log("police: the game's code for its wanted areas is not as expected: routes do not go round them");
    if (!g_search_works)
        log("police: the game's code for the search circle is not as expected: routes do not go round it");
}

// The game's hash table: groups of 16 entries, a byte for each first (negative: empty), then a number and a
// pointer each.
template <class F> void each_entry(const std::uint8_t* table, F f)
{
    const auto groups = rd<std::uint32_t>(table);
    const auto* first = rd<const std::uint8_t*>(table, 8);
    if (!first || groups > 4096)
        return;
    for (std::size_t i = 0; i < std::size_t{groups} * 16; ++i) {
        const std::uint8_t* group = first + (i >> 4) * 0x110;
        if (static_cast<std::int8_t>(group[i & 15]) < 0)
            continue;
        if (const auto* value = rd<const std::uint8_t*>(group, 0x18 + (i & 15) * 16))
            f(rd<std::uint32_t>(group, 0x10 + (i & 15) * 16), value);
    }
}

// The game's pools: the items, how large and how many, and a word each that says whether it is in use.
template <class F> void each_item(const std::uint8_t* pool, std::uint32_t least_size, F f)
{
    const auto *items = rd<const std::uint8_t*>(pool), *use = rd<const std::uint8_t*>(pool, 0x28);
    const auto size = rd<std::uint32_t>(pool, 8), count = rd<std::uint32_t>(pool, 0xC), mask = rd<std::uint32_t>(pool, 0x30);
    if (!items || !use || size < least_size || count > 0x1FFFF)
        return;
    for (std::size_t i = 0; i < count; ++i)
        if (!(~rd<std::uint32_t>(use, i * 4) & mask))
            f(items + i * size);
}

fc::HeatArea circle(float x, float y, float r) { return {{x - r, y - r}, {x + r, y + r}, x, y, r, {}}; }

void add_area(fc::HeatArea area)
{
    for (int i = 0; i < 2; ++i)
        if (!(std::fabs(area.low[i]) < 30000.0f && std::fabs(area.high[i]) < 30000.0f && area.low[i] < area.high[i]))
            return;
    if (g_heat_read.size() < 64 && std::find(g_heat_read.begin(), g_heat_read.end(), area) == g_heat_read.end()) // several crimes in one place
        g_heat_read.push_back(std::move(area));
}

void add_crime(const std::uint8_t* crime, std::uint32_t now)
{
    const auto end = rd<std::uint32_t>(crime, 0xE8), count = rd<std::uint32_t>(crime, 4);
    if (!rd<std::uint32_t>(crime, 0xD0) || (end && static_cast<std::int32_t>(end - now) <= 0) || count > 64)
        return;
    if (!count) {
        if (const float r = rd<float>(crime, 0x110); r > 1.0f)
            add_area(circle(rd<float>(crime, 0x100), rd<float>(crime, 0x104), r));
        return;
    }
    const auto* list = rd<const std::uint8_t*>(crime, 8);
    for (std::uint32_t i = 0; list && i < count; ++i) {
        const auto* place = rd<const std::uint8_t*>(list, i * 8);
        const auto* shape = place ? rd<const std::uint8_t*>(place) : nullptr;
        const auto* line = shape ? rd<const std::uint8_t*>(shape, 0x18) : nullptr;
        const auto* points = line ? rd<const std::uint8_t*>(line, 8) : nullptr;
        const std::uint32_t n = points ? rd<std::uint16_t>(line, 0x10) : 0;
        if (n < 3 || n > 4096)
            continue;
        fc::HeatArea area{};
        std::memcpy(area.low, shape + 0x90, 8);
        std::memcpy(area.high, shape + 0xA0, 8);
        for (std::uint32_t k = 0; k < n; ++k)
            area.edge.push_back({rd<float>(points, k * 16), rd<float>(points, k * 16 + 4)});
        add_area(std::move(area));
    }
}

void read_records() // with the game's lock on them held
{
    const auto* me = title_value<const std::uint8_t*>(kPlayerPedRva);
    const auto* all = title_value<const std::uint8_t*>(kRecordsRva);
    if (!me || !all)
        return;
    const auto now = title_call<std::uint32_t, const void*, int>(kClockNowRva, title(kGameClockRva), 1970);
    each_item(all, 0x68, [&](const std::uint8_t* record) {
        if ((rd<std::uint64_t>(record, 8) & ~std::uint64_t{15}) != reinterpret_cast<std::uint64_t>(me))
            return;
        each_entry(record + 0x58, [&](std::uint32_t, const std::uint8_t* whom) {
            each_entry(whom, [&](std::uint32_t faction, const std::uint8_t* crimes) {
                if (!title_call<bool, std::uint32_t, std::uint32_t, bool>(kFactionIsRva, faction, 0u, false))
                    return;
                const auto count = rd<std::uint32_t>(crimes, 4);
                const auto* list = rd<const std::uint8_t*>(crimes, 8);
                for (std::uint32_t k = 0; list && count <= 1024 && k < count; ++k)
                    if (const auto* crime = rd<const std::uint8_t*>(list, k * 8))
                        add_crime(crime, now);
            });
        });
    });
}

bool g_searched = false; // the police search in a circle now
void read_search() // the game leaves the circle and its incident behind after a chase, with phase 0
{
    const auto* all = title_value<const std::uint8_t*>(kIncidentsRva);
    const auto* at = reinterpret_cast<const float*>(title(kSearchCircleRva));
    const float x = at[0], y = at[1], r = at[4];
    if (!all || !(std::fabs(x) < 30000.0f && std::fabs(y) < 30000.0f && r > 1.0f && r < 10000.0f))
        return;
    each_item(all, 0xB270, [&](const std::uint8_t* p) {
        if (g_searched || rd<std::uint32_t>(p, 0x2B58) != 1 || !rd<std::uint32_t>(p, 0xB22C) || !(rd<std::uint32_t>(p, 0xB26C) & 0x80000000)
            || !(std::hypot(rd<float>(p, 0x2AD0) - x, rd<float>(p, 0x2AD4) - y) < 1.0f))
            return;
        g_searched = true;
        add_area(circle(x, y, r));
    });
}

// Whether the route drawn now runs through an area for more than a few metres.
bool g_runs_inside = false;
void runs_inside()
{
    g_runs_inside = false;
    const std::uint8_t* slot = gps_slot(kWaypointSlot);
    const std::uint32_t count = slot && slot[kSlotKind] == kBlipKind ? rd<std::uint32_t>(slot, 0x10) : 0;
    if (count < 2 || count > 2560)
        return;
    float inside = 0.0f;
    for (std::uint32_t i = 0; i + 1 < count; ++i) {
        const Point a = rd<Point>(slot, 0xA0 + i * 16), b = rd<Point>(slot, 0xB0 + i * 16);
        const float length = apart(a, b);
        if (!(length < 5000.0f))
            return;
        if (std::any_of(g_heat_read.begin(), g_heat_read.end(), [&](const fc::HeatArea& h) { return h.has((a.x + b.x) / 2.0f, (a.y + b.y) / 2.0f); }))
            inside += length;
    }
    g_runs_inside = inside > 50.0f;
}

// Once a second. An area that comes or goes plans the route again if that can change it, but not while the
// police see the player (the circle moves then) and not over and over.
void heat_tick()
{
    static std::uint64_t next = 0, changed = 0, planned = 0;
    static bool searched_was = false;
    const std::uint64_t now = GetTickCount64();
    if (g_heat_dead || !g_route_works || (!g_records_work && !g_search_works) || now < next)
        return;
    next = now + 1000;
    const bool on = option(L"avoid_police", true);
    g_heat_read.clear();
    g_searched = false;
    int stars = 0;
    bool good = true;
    if (on) {
        Call me, wanted;
        if (!me.run(n_player_ped) || !(me.returns[0] | me.returns[1]))
            return;
        wanted.push_u64(me.returns[0]);
        wanted.push_u64(me.returns[1]);
        if (!wanted.run(n_wanted))
            return;
        stars = static_cast<std::int32_t>(wanted.returns[0]);
        if (g_records_work) {
            title_call<void, void*>(kLockRva, title(kRecordLockRva));
            good = safely(&read_records);
            title_call<void, void*>(kUnlockRva, title(kRecordLockRva));
        }
        if (good && g_search_works && stars > 0)
            good = safely(&read_search);
    }
    if (!good) {
        g_heat_dead = true;
        g_heat_read.clear();
        log("police: a fault in reading the game's wanted areas: routes no longer go round them");
    }
    if (g_searched != searched_was)
        log(g_searched ? "police: they search in a circle now" : "police: they search no longer");
    searched_was = g_searched;
    {
        const Locked hold(g_route_lock);
        if (!(g_police == g_heat_read)) {
            if (g_police.size() != g_heat_read.size())
                log("police: %zu areas to go round", g_heat_read.size());
            g_police = g_heat_read;
            g_police_fresh = true;
            changed = now;
        }
    }
    if (!changed || (stars > 0 && !g_searched) || now - changed < 2000 || (planned && now - planned < 20000))
        return;
    changed = 0;
    if (!g_police_fresh) // the last route knew them already
        return;
    if (g_police_mattered || (safely(&runs_inside) && g_runs_inside)) {
        planned = now;
        route_changed();
    }
}
