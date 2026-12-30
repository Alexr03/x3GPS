// x3GPS's stops: a click on the map adds one to the route, a click on one takes it away, holding the mouse
// button on a place puts it where it costs the least driving, and the nearest shop of a kind can be put in.
// Not a header: x3gps.cpp includes this inside its namespace, after route.inc.
//
// The map's code, its icons and which icon is what kind of place are from GPS-Tools by Broekmans (MIT, see
// vendor/gps-tools). The route always ends at the player's own waypoint; what lies before it is g_stops.

// The game's map icons: one pool of them. (+0 the icons, +8 bytes each, +0xC places, +0x28 a dword each:
// uses << 24 | 0xFFFFFF where one is.)
constexpr std::uint32_t kIconPoolRva = 0x7BC6828, kMapIcon = 0x150, kMapIconAt = 0xD0, kMapIconSprite = 0x110, kMapIconHandle = 0x140,
                        kMapIconGoing = 0x14A, kMapIconPicture = 0x100, kMapIconColour = 0x120, kMapIconStyles = 0x44, kMapIconStyleList = 0x48;
constexpr std::uint32_t kWaypointRva = 0x74FC268; // the player's waypoint: +8 its icon, +0x10 what it follows, +0x14 where it is
constexpr std::uint32_t kFollowsPlace = 0x1FFFF;
constexpr std::uint32_t kIconMakerRva = 0x999ABD0, kIconKindRva = 0x74FC260, // +0x118 the kind of icon a waypoint has
                        kMakeIconRva = 0xC1C150,                             // icon* (maker, kind, place**): takes the place over
                        kDropIconRva = 0x1F13D0,                             // void (maker, handle)
                        kAllocRva = 0x4F97130,                               // void* (bytes): the game frees the place with the icon
                        kPlaceClassRva = 0x66E0090,                          // a place: this table, +8 0x168, +0x10 x, y, z
                        kPaintIconRva = 0x2A577E0,                           // void (icon, 0xAABBGGRR)
                        kAddStyleRva = 0xC1BB10, kTakeStyleRva = 0x17F70E0;  // void (icon, style)
constexpr std::uint32_t kSetWaypointRva = 0x22E06E0,   // void (waypoint, x and y, z, icon to put it on or null)
                        kClearWaypointRva = 0x22ADAA0, // void (waypoint, 0)
                        kMapClearRva = 0x232547F,      // the map's call of that, for a click on the waypoint itself
                        kMapUpdateRva = 0x2325160,     // void (cursor): once a frame while the map is open
                        kMapPressRva = 0x2324150;      // bool (cursor): what lies under it, for a press
constexpr std::size_t kCursorHover = 0x7C, kCursorPress = 0xB0, kCursorPick = 0xB1, // the icon under it; the two flags of a press for the waypoint
                      kCursorAt = 0x140, kViewCentre = 0x300;                       // where the cursor is, in pixels; the middle of the map, and the height it is seen from
constexpr std::uint32_t kRing = 0x3900F5CF; // the style of an icon chosen as the waypoint
constexpr std::uint32_t kPinColours[kStopMost] = {0xFF2ED2FF, 0xFF1A82FF, 0xFF3C3CF0, 0xFFC864FF, 0xFFFF5AA0, 0xFFFF7D41, 0xFF5AC85A, 0xFFF5F5F5};

struct Code {
    std::uint32_t rva;
    std::uint8_t count, bytes[16];
};
constexpr Code kIconCode[] = { // only called
    {kMakeIconRva, 8, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC}},
    {kDropIconRva, 8, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x85, 0xD2, 0x74}},
    {kAllocRva, 6, {0xBA, 0x10, 0, 0, 0, 0xE9}},
    {kPaintIconRva, 8, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x8A, 0x81}},
    {kAddStyleRva, 8, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x8A, 0x81}},
    {kTakeStyleRva, 8, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x8A, 0x81}},
    {kSetWaypointRva, 8, {0x48, 0x83, 0xEC, 0x38, 0xC5, 0xFB, 0x10, 0x02}},
};
// kMapPressRva is not checked: it is only called, and Vodka Continued patches its first 20 bytes for wide
// screens, in two places and not always in the same order as x3GPS starts.
constexpr Code kMapClear = {kMapClearRva - 7, 8, {0x74, 0x4C, 0x4C, 0x89, 0xF1, 0x31, 0xD2, 0xE8}};
constexpr Code kMapUpdate = {kMapUpdateRva, 6, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x68}}; // whole instructions, for the detour

std::atomic<int> g_stops_state{kStopsOn};     // for the menu
std::atomic<bool> g_stops_dead{false};       // a fault in here: the map is the game's own again
bool g_icons_work = false;                   // the game's icons are as this was written for: the route can be changed
bool g_stops_work = false;                   // and so is the map: clicks there add stops
std::atomic<std::uint64_t> g_map_seen{0};    // when the map was last open
Place g_end;                                 // the waypoint the stops belong to, under g_route_lock
Point g_me;                                  // the player, on the tick and the map: they never run at once
bool g_me_known = false;

// What the menu and x3Console ask for; the tick does it, or the open map.
std::atomic<Do> g_do{Do::Nothing};
std::atomic<int> g_find_metres{kFindUnknown}; // to the nearest place of the kind chosen
std::atomic<std::uint64_t> g_menu_open_at{0};

int stops_mode() { return ini_int(L"stops", 1); } // 0 off, 1 every click, 2 with T held

// --- icons ---

const std::uint8_t* icon_of(std::uint32_t handle) // null when the game has taken it away
{
    const auto* pool = title_value<const std::uint8_t*>(kIconPoolRva);
    if (!pool || rd<std::uint32_t>(pool, 8) != kMapIcon)
        return nullptr;
    const auto *icons = rd<const std::uint8_t*>(pool), *taken = rd<const std::uint8_t*>(pool, 0x28);
    const std::uint32_t i = handle >> 8;
    if (!icons || !taken || i >= rd<std::uint32_t>(pool, 0xC) || rd<std::uint32_t>(taken, i * 4) != ((handle & 0xFF) << 24 | 0xFFFFFF))
        return nullptr;
    const std::uint8_t* icon = icons + std::size_t{i} * kMapIcon;
    return rd<std::uint32_t>(icon, kMapIconHandle) == handle && !icon[kMapIconGoing] ? icon : nullptr;
}

std::uint32_t make_pin(Point at) // 0 when the game made none
{
    auto* maker = title_value<void*>(kIconMakerRva);
    const auto* kinds = title_value<const std::uint8_t*>(kIconKindRva);
    auto* place = maker && kinds ? title_call<std::uint8_t*, std::size_t>(kAllocRva, 0x20) : nullptr;
    if (!place)
        return 0;
    const void* table = title(kPlaceClassRva);
    const std::uint16_t what = 0x168;
    std::memset(place, 0, 0x20);
    std::memcpy(place, &table, 8);
    std::memcpy(place + 8, &what, 2);
    std::memcpy(place + 0x10, &at.x, 12);
    const auto* icon = title_call<const std::uint8_t*, void*, std::uint32_t, std::uint8_t**>(kMakeIconRva, maker, rd<std::uint32_t>(kinds, 0x118), &place);
    if (place) // not taken over: freed as the game does it
        reinterpret_cast<void(GAMEAPI*)(void*, int)>(rd<void*>(table, 32))(place, 1);
    return icon ? rd<std::uint32_t>(icon, kMapIconHandle) : 0;
}

void drop_pin(const Stop& s) // an icon of the game's own stays, and dress_icons takes its ring off
{
    if (!s.on_icon && icon_of(s.handle))
        title_call<void, void*, std::uint32_t>(kDropIconRva, title_value<void*>(kIconMakerRva), s.handle);
}

bool has_style(const std::uint8_t* icon, std::uint32_t style)
{
    const auto count = rd<std::uint32_t>(icon, kMapIconStyles);
    const auto* list = rd<const std::uint32_t*>(icon, kMapIconStyleList);
    return list && count <= 64 && std::find(list, list + count, style) != list + count;
}

const std::uint8_t* waypoint_icon()
{
    const auto* w = title_value<const std::uint8_t*>(kWaypointRva);
    const auto* icon = w ? rd<const std::uint8_t*>(w, 8) : nullptr;
    return icon && !icon[kMapIconGoing] ? icon : nullptr;
}

// The player's waypoint from the game's own memory, so with the map open too.
bool waypoint_place(Place& out)
{
    const std::uint8_t* icon = waypoint_icon();
    if (!icon)
        return false;
    const auto* w = title_value<const std::uint8_t*>(kWaypointRva);
    out = {rd<Point>(icon, kMapIconAt), 0};
    if (rd<std::uint32_t>(w, 0x10) == kFollowsPlace) // a new icon gets its place a frame later, the waypoint has it at once
        std::memcpy(&out.at.x, w + 0x14, 8);
    // On an icon of the game's own (a shop): that icon is the waypoint then, and has no pin.
    const auto count = rd<std::uint32_t>(icon, kMapIconStyles), handle = rd<std::uint32_t>(icon, kMapIconHandle);
    const auto* list = rd<const std::uint32_t*>(icon, kMapIconStyleList);
    const auto* kinds = title_value<const std::uint8_t*>(kIconKindRva);
    if (kinds && count && count <= 64 && list && list[0] != rd<std::uint32_t>(kinds, 0x118) && icon_of(handle) == icon)
        out.icon = handle;
    return std::isfinite(out.at.x) && std::isfinite(out.at.y) && std::isfinite(out.at.z);
}

float apart(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

void put_waypoint(const Place& to)
{
    auto* w = title_value<std::uint8_t*>(kWaypointRva);
    if (!w)
        return;
    const float xy[2] = {to.at.x, to.at.y};
    const std::uint8_t* icon = to.icon ? icon_of(to.icon) : nullptr;
    alignas(16) std::uint32_t target[16] = {to.icon, kFollowsPlace}; // an icon and no thing in the world
    const bool on = icon && apart(rd<Point>(icon, kMapIconAt), to.at) < 5.0f;
    if (on) // there has to be none then
        title_call<void, void*, std::uint32_t>(kClearWaypointRva, w, 0);
    title_call<void, void*, const float*, float, void*>(kSetWaypointRva, w, xy, to.at.z, on ? target : nullptr);
}

// --- the list ---

std::vector<Stop> stops_now()
{
    const Locked hold(g_route_lock);
    return g_stops;
}

// Of a stop that is made: a pin in a colour no other has, or the game's icon it is on.
Stop make_stop(const Place& p, const std::vector<Stop>& others)
{
    Stop s;
    s.at = p.at;
    s.on_icon = p.icon && icon_of(p.icon);
    s.handle = s.on_icon ? p.icon : make_pin(p.at);
    const int last = others.empty() ? -1 : others.back().number;
    for (int i = 1; i <= static_cast<int>(kStopMost); ++i) {
        s.number = (last + i) % static_cast<int>(kStopMost);
        if (std::none_of(others.begin(), others.end(), [&](const Stop& o) { return o.number == s.number; }))
            break;
    }
    return s;
}

template <class F> int drop_stops(F which) // how many
{
    std::vector<Stop> gone;
    {
        const Locked hold(g_route_lock);
        std::vector<Stop> kept;
        for (const Stop& s : g_stops)
            (which(s) ? gone : kept).push_back(s);
        g_stops.swap(kept);
    }
    for (const Stop& s : gone)
        drop_pin(s);
    return static_cast<int>(gone.size());
}
void clear_stops()
{
    if (drop_stops([](const Stop&) { return true; }))
        route_changed();
}

// The whole route as places, the waypoint last; empty without one.
std::vector<Place> route_now()
{
    std::vector<Place> places;
    Place end;
    if (!waypoint_place(end))
        return places;
    for (const Stop& s : stops_now())
        places.push_back({s.at, s.on_icon ? s.handle : 0});
    places.push_back(end);
    return places;
}

// Makes the route go to these places, in this order.
void set_route(const std::vector<Place>& places)
{
    if (places.empty() || places.size() > kStopMost + 1)
        return;
    std::vector<Stop> old = stops_now(), stops;
    for (std::size_t i = 0; i + 1 < places.size(); ++i) {
        const auto same = std::find_if(old.begin(), old.end(), [&](const Stop& s) { return apart(s.at, places[i].at) < 1.0f; });
        if (same != old.end()) { // kept with its pin and what is known of it
            stops.push_back(*same);
            old.erase(same);
            continue;
        }
        std::vector<Stop> others = stops;
        others.insert(others.end(), old.begin(), old.end());
        if (const Stop s = make_stop(places[i], others); s.handle)
            stops.push_back(s);
    }
    {
        const Locked hold(g_route_lock);
        g_stops = stops;
        g_end = places.back();
    }
    for (const Stop& s : old)
        drop_pin(s);
    route_changed();
    Place now;
    if (!waypoint_place(now) || apart(now.at, places.back().at) > 1.0f)
        put_waypoint(places.back());
}

// The last stop becomes the end: the player was at the waypoint before it, or took the waypoint away.
bool end_at_last_stop()
{
    std::vector<Place> places;
    for (const Stop& s : stops_now())
        places.push_back({s.at, s.on_icon ? s.handle : 0});
    if (places.empty())
        return false;
    log("stops: the last one is the route's end now");
    set_route(places);
    return true;
}

// The pins' colours, and the ring round the game's own icons that are stops. The game may do either a frame
// after it is asked, so nothing is asked twice within 300 ms.
void dress_icons()
{
    static std::vector<std::pair<std::uint32_t, std::uint64_t>> asked;
    static std::vector<std::uint32_t> ringed;
    const std::uint64_t now = GetTickCount64();
    asked.erase(std::remove_if(asked.begin(), asked.end(), [&](const auto& a) { return now - a.second >= 300; }), asked.end());
    const std::vector<Stop> stops = stops_now();
    const std::uint8_t* own = waypoint_icon();
    auto style = [&](std::uint32_t rva, const std::uint8_t* icon, std::uint32_t what) { title_call<void, const void*, std::uint32_t>(rva, icon, what); };
    for (std::size_t i = 0; i < ringed.size();) {
        if (std::any_of(stops.begin(), stops.end(), [&](const Stop& s) { return s.on_icon && s.handle == ringed[i]; })) {
            ++i;
            continue;
        }
        const std::uint8_t* icon = icon_of(ringed[i]);
        if (icon && icon != own && has_style(icon, kRing)) // on the waypoint it is the game's own
            style(kTakeStyleRva, icon, kRing);
        ringed.erase(ringed.begin() + static_cast<std::ptrdiff_t>(i));
    }
    for (const Stop& s : stops) {
        const std::uint8_t* icon = icon_of(s.handle);
        if (!icon || std::any_of(asked.begin(), asked.end(), [&](const auto& a) { return a.first == s.handle; }))
            continue;
        if (s.on_icon) {
            if (std::find(ringed.begin(), ringed.end(), s.handle) == ringed.end())
                ringed.push_back(s.handle);
            if (has_style(icon, kRing))
                continue;
            style(kAddStyleRva, icon, kRing);
        } else {
            const auto* paint = rd<const std::uint8_t*>(icon, kMapIconColour); // +0x10 the colour, +0x14 1 when it is not of the game's palette
            if (paint && paint[0x14] == 1 && rd<std::uint32_t>(paint, 0x10) == kPinColours[s.number])
                continue;
            style(kPaintIconRva, icon, kPinColours[s.number]);
        }
        asked.push_back({s.handle, now});
    }
}

// --- the finder ---
//
// It knows only the icons on the player's own map: the game makes a shop's when the player discovers it.

constexpr std::uint32_t kPlaceKinds[][8] = { // the pictures of each kind, in the order of the menu's kPlaceNames
    {0x66DB6F9D},                                                                         // Gun store
    {0x6A226E4E},                                                                         // Gas station
    {0x79B23F08},                                                                         // Garage
    {0x81D65F88, 0xC5CA9293, 0x19352B37, 0x4FDC4A20, 0xBE6BE285},                         // Car workshop
    {0x40523E2E},                                                                         // Pay 'n' Spray
    {0xC3FC38E7},                                                                         // Car wash
    {0x881D1193, 0x849B1D6F, 0x944EC65D},                                                 // Food
    {0x48B01986},                                                                         // Convenience store
    {0xD78F60F5},                                                                         // Liquor store
    {0x7602FCD1},                                                                         // Bar
    {0x3B82B0C7, 0x31E11456, 0x8FA3C7FF, 0xF33EC03A, 0xB6F0D362, 0x65FAEDAD},             // Clothes and shoes
    {0x93B89D7C},                                                                         // Hairdresser
    {0xB634C66C},                                                                         // Tattoo parlor
    {0x6A1DF6AB},                                                                         // Pawn shop
    {0x9AF6BE37, 0xB3BC59B5},                                                             // Jewelry store
    {0x51B0943E},                                                                         // Electronics
    {0x018AF01D, 0xE6C0D2AA, 0x759B4B45, 0xBAFB178B, 0x7A9FBA11, 0x34CA6433, 0x2264ACE3}, // Shooting range
    {0x9386A142},                                                                         // Home
    {0xC9A8F541},                                                                         // Hotel or motel
};
static_assert(std::size(kPlaceKinds) == kPlaceKindCount);
constexpr float kAlongRoute = 750.0f;  // this far beside the route is still along it
constexpr std::size_t kMeasured = 5;   // so many of the nearest are measured by road

std::vector<Place> places_of(int kind)
{
    std::vector<Place> out;
    const auto* pool = title_value<const std::uint8_t*>(kIconPoolRva);
    if (!pool || rd<std::uint32_t>(pool, 8) != kMapIcon || kind < 0 || kind >= static_cast<int>(kPlaceKindCount))
        return out;
    const auto* icons = rd<const std::uint8_t*>(pool);
    const auto count = rd<std::uint32_t>(pool, 0xC);
    if (!icons || count > 20000)
        return out;
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint8_t* icon = icons + std::size_t{i} * kMapIcon;
        const auto picture = rd<std::uint32_t>(icon, kMapIconPicture), handle = rd<std::uint32_t>(icon, kMapIconHandle);
        if (!picture || std::find(std::begin(kPlaceKinds[kind]), std::end(kPlaceKinds[kind]), picture) == std::end(kPlaceKinds[kind]))
            continue;
        const Point at = rd<Point>(icon, kMapIconAt);
        // Without a sprite or at 0, 0 it is the game's example of its kind; hidden, the player has not found it.
        if (handle >> 8 != i || icon_of(handle) != icon || !rd<std::uint32_t>(icon, kMapIconSprite) || !rd<std::uint32_t>(icon, kMapIconStyles)
            || has_style(icon, kHiddenModifier) || !std::isfinite(at.x) || !std::isfinite(at.y) || std::hypot(at.x, at.y) < 1.0f)
            continue;
        out.push_back({at, handle});
    }
    return out;
}

void ask_search(Ask what, std::vector<Place> choices, std::vector<Place> route, std::size_t before)
{
    const Locked hold(g_route_lock);
    g_question = {};
    g_question.what = what;
    g_question.choices = std::move(choices);
    g_question.route = std::move(route);
    g_question.before = before;
    g_question.version = g_route_version;
    g_question.at = GetTickCount64();
}

// The nearest place of a kind as the first stop, or, along, the one that is the least detour between the
// others. Straight lines say which at once; then the search measures the nearest few by road.
void find_place(int kind, bool along)
{
    const std::vector<Place> route = route_now();
    std::vector<Place> found = places_of(kind);
    found.erase(std::remove_if(found.begin(), found.end(),
                               [&](const Place& p) { return std::any_of(route.begin(), route.end(), [&](const Place& r) { return apart(r.at, p.at) < 3.0f; }); }),
                found.end());
    if (!g_me_known || found.empty() || route.size() > kStopMost || (along && route.empty())) {
        log("find: %s", found.empty() ? "none of that kind on the player's map" : route.size() > kStopMost ? "the route is full" : "no route to add it to");
        return;
    }
    std::vector<fc::Dir> line{{g_me.x, g_me.y}}, ends;
    for (const Place& p : route)
        line.push_back({p.at.x, p.at.y}), ends.push_back({p.at.x, p.at.y});
    if (const std::uint8_t* slot = along ? gps_slot(kWaypointSlot) : nullptr; slot && slot[kSlotKind] == kBlipKind)
        if (const auto count = rd<std::uint32_t>(slot, 0x10); count >= 2 && count <= 2560) { // the route's own points, when it is drawn
            line.clear();
            for (std::uint32_t i = 0; i < count; ++i)
                line.push_back({rd<float>(slot, 0xA0 + i * 16), rd<float>(slot, 0xA4 + i * 16)});
        }
    const RouteLine drawn(line);
    auto away = [&](const Place& p) { return along ? drawn.beside(p.at.x, p.at.y).off : apart(p.at, g_me); };
    std::sort(found.begin(), found.end(), [&](const Place& a, const Place& b) { return away(a) < away(b); });
    if (along && away(found[0]) > kAlongRoute) {
        log("find: the nearest one is %.0f m from the route", away(found[0]));
        return;
    }
    found.resize((std::min)(found.size(), kMeasured));
    if (along)
        found.erase(std::remove_if(found.begin(), found.end(), [&](const Place& p) { return away(p) > kAlongRoute; }), found.end());
    const std::size_t before = along ? drawn.turnOf(drawn.beside(found[0].at.x, found[0].at.y).along, ends) : 0;
    std::vector<Place> with = route;
    with.insert(with.begin() + static_cast<std::ptrdiff_t>(before), found[0]);
    set_route(with);
    log("find: %zu near, the nearest %.0f m away", found.size(), away(found[0]));
    if (found.size() > 1 || along)
        ask_search(along ? Ask::Along : Ask::Nearest, found, route, before);
}

// The last place of the route, which was just added at its end, goes where it costs the least driving.
void fit_last()
{
    std::vector<Place> route = route_now();
    if (route.size() < 2 || !g_me_known)
        return;
    const Place added = route.back();
    route.pop_back();
    std::vector<Place> all{{g_me, 0}};
    all.insert(all.end(), route.begin(), route.end());
    all.push_back(added);
    std::vector<std::vector<float>> d(all.size(), std::vector<float>(all.size()));
    for (std::size_t a = 0; a < all.size(); ++a)
        for (std::size_t b = 0; b < all.size(); ++b)
            d[a][b] = apart(all[a].at, all[b].at);
    const std::size_t before = leastDetour(d, route.size()).before;
    std::vector<Place> with = route;
    with.insert(with.begin() + static_cast<std::ptrdiff_t>(before), added);
    set_route(with);
    log("stops: a place held on the map is number %zu of %zu", before + 1, with.size());
    ask_search(Ask::Along, {added}, route, before);
}

// Takes the search's answer: the route is changed when the roads say something else than straight lines did.
void take_answer()
{
    Question q;
    {
        const Locked hold(g_route_lock);
        if (g_question.what == Ask::None || (!g_question.answered && GetTickCount64() - g_question.at < 5000))
            return;
        q = g_question;
        g_question = {};
    }
    if (!q.answered || q.version != g_route_version) // the route is another one by now
        return;
    std::vector<Place> with = q.route;
    if (q.what == Ask::Order) {
        if (q.order.size() != q.route.size())
            return;
        for (std::size_t i = 0; i < with.size(); ++i)
            with[i] = q.route[static_cast<std::size_t>(q.order[i]) - 1];
    } else {
        with.insert(with.begin() + static_cast<std::ptrdiff_t>(q.before), q.choices[static_cast<std::size_t>(q.which)]);
    }
    const std::vector<Place> is = route_now();
    if (is.size() == with.size() && std::equal(is.begin(), is.end(), with.begin(), [](const Place& a, const Place& b) { return apart(a.at, b.at) < 1.0f; }))
        return;
    set_route(with);
    log("stops: measured by road, the route is changed");
}

void obey()
{
    if (g_do == Do::Drive) // drive_tick has it, once the map is closed
        return;
    const Do what = g_do.exchange(Do::Nothing);
    if (what == Do::Nothing)
        return;
    if (*title(kMissionRva)) {
        log("stops: not during a mission");
    } else if (what == Do::Clear) {
        clear_stops();
        if (waypoint_icon())
            title_call<void, void*, std::uint32_t>(kClearWaypointRva, title_value<void*>(kWaypointRva), 0);
    } else if (what == Do::Order) {
        const std::vector<Place> route = route_now();
        if (route.size() > 2) {
            route_changed(); // for the search to run
            ask_search(Ask::Order, {}, route, 0);
        }
    } else {
        find_place(ini_int(L"find_kind", 0), what == Do::Along);
    }
}

void measure_nearest() // for the menu, while it is open
{
    static std::uint64_t next = 0;
    const std::uint64_t now = GetTickCount64();
    if (now < next || now - g_menu_open_at > 1000 || !g_me_known)
        return;
    next = now + 500;
    float least = 1e9f;
    for (const Place& p : places_of(ini_int(L"find_kind", 0)))
        least = (std::min)(least, apart(p.at, g_me));
    g_find_metres = least < 1e9f ? static_cast<int>(least) : kFindNone;
}

// --- the open map ---

using MapUpdate = void(GAMEAPI*)(std::uint8_t*);
MapUpdate g_map_update = nullptr;
bool g_end_deleted = false; // by the click being handled

void GAMEAPI map_clear_hook(void* waypoint, std::uint32_t how)
{
    title_call<void, void*, std::uint32_t>(kClearWaypointRva, waypoint, how);
    g_end_deleted = true;
}

struct Press {
    enum { Plain, Remove, Add, Full } kind = Plain;
    bool waiting = false, key = false, fit = false; // waiting: the game was not ready for it last frame
    std::uint32_t stop = 0;
    bool had = false;
    Place was;
} g_press;
struct Hold {
    bool down = false, moved = false, fired = false, waits = false;
    std::uint64_t since = 0, frame = 0;
    POINT at{};
    float cursor[2] = {}; // the game's own cursor, and the map's middle: while the map is dragged the system's may stand still
    Point centre;
} g_hold;
constexpr std::uint64_t kHoldMs = 500;
constexpr int kHoldStill = 8; // pixels: more than that moves the map
constexpr float kCentreStill = 1.0f; // metres

bool in_front()
{
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}
bool key_down(int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; }

// The view the cursor's owner has, or null when the game itself would not touch its map now.
const std::uint8_t* map_view(const std::uint8_t* cursor)
{
    const auto* owner = rd<const std::uint8_t*>(cursor, 0x30);
    const auto* view = owner ? rd<const std::uint8_t*>(owner, 0x10) : nullptr;
    return view && rd<const std::uint8_t*>(view) == title(0x619E740) && rd<std::uint64_t>(view, 0x1C0) && !rd<std::uint32_t>(view, 0x450) ? view : nullptr;
}

// Whether holding the button can put a stop in here: there is a route, and it is on none of its own places.
bool can_hold(const std::uint8_t* cursor)
{
    if (!stops_mode() || *title(kMissionRva) || !waypoint_icon())
        return false;
    const auto hover = rd<std::uint32_t>(cursor, kCursorHover);
    if (!hover)
        return true;
    const std::vector<Stop> stops = stops_now();
    return rd<std::uint32_t>(waypoint_icon(), kMapIconHandle) != hover
        && std::none_of(stops.begin(), stops.end(), [&](const Stop& s) { return s.handle == hover; });
}

// The mouse button held down on a place. It counts while the button is still down, as on a phone. The game may
// report its own press when the button goes down or when it comes up: the first is kept back until it is
// clear what it means, the second dropped after a hold. True in the frame that begins one.
bool hold_frame(std::uint8_t* cursor, bool front, bool press)
{
    Hold& h = g_hold;
    const std::uint64_t now = GetTickCount64();
    const bool down = front && key_down(VK_LBUTTON);
    POINT p{};
    GetCursorPos(&p);
    const float x = rd<float>(cursor, kCursorAt), y = rd<float>(cursor, kCursorAt + 4);
    const std::uint8_t* view = map_view(cursor);
    const Point centre = view ? rd<Point>(view, kViewCentre) : h.centre;
    if (now - h.frame > 500) { // the map was closed: a button down since then does not count
        h.waits = h.fired = false;
        h.moved = true;
        h.down = down;
    }
    h.frame = now;
    if (down && !h.down) {
        h.since = now;
        h.at = p;
        h.cursor[0] = x, h.cursor[1] = y;
        h.centre = centre;
        h.moved = h.fired = h.waits = false;
    }
    h.down = down;
    if (!front || std::abs(p.x - h.at.x) > kHoldStill || std::abs(p.y - h.at.y) > kHoldStill || std::abs(x - h.cursor[0]) > kHoldStill
        || std::abs(y - h.cursor[1]) > kHoldStill || apart(centre, h.centre) > kCentreStill)
        h.moved = h.moved || down || !front;
    auto ask = [&] {
        if (!map_view(cursor))
            return false;
        cursor[kCursorPick] = title_call<bool, void*>(kMapPressRva, cursor); // it sets the other flag itself
        return cursor[kCursorPick] != 0;
    };
    if (press && !g_press.waiting) {
        if (h.fired) { // the button coming up after a hold
            cursor[kCursorPress] = cursor[kCursorPick] = 0;
            return false;
        }
        if (down && !h.moved && can_hold(cursor)) {
            h.waits = true;
            cursor[kCursorPress] = cursor[kCursorPick] = 0;
        } else {
            h.moved = true; // the game has this press: holding on does nothing more
        }
    }
    if (down && !h.moved && !h.fired && !g_press.waiting && now - h.since >= kHoldMs && can_hold(cursor)) {
        h.waits = false;
        h.fired = true;
        return ask();
    }
    if (h.waits && (!down || h.moved)) { // an ordinary click after all
        h.waits = false;
        if (front)
            ask();
    }
    return false;
}

std::uint8_t* g_cursor = nullptr;

// Before the game handles a frame of the open map.
void before_map()
{
    std::uint8_t* cursor = g_cursor;
    Press& p = g_press;
    static std::uint64_t key_at = 0;
    const std::uint64_t now = GetTickCount64();
    const bool front = in_front();
    if (front && key_down('T'))
        key_at = now;
    const bool key = key_at && now - key_at <= 300;
    const bool held = hold_frame(cursor, front, cursor[kCursorPress] == 1 && cursor[kCursorPick] == 1);
    g_end_deleted = false;
    if (cursor[kCursorPress] != 1 || cursor[kCursorPick] != 1) { // no press for the waypoint
        p = {};
        return;
    }
    if (!p.waiting)
        p.key = key || held, p.fit = held;
    p.kind = Press::Plain;
    const auto hover = rd<std::uint32_t>(cursor, kCursorHover);
    const std::vector<Stop> stops = stops_now();
    for (const Stop& s : stops)
        if (hover && s.handle == hover) { // on a stop: that one goes, and the game does nothing
            p.kind = Press::Remove;
            p.stop = hover;
            cursor[kCursorPick] = 0;
            return;
        }
    p.had = waypoint_place(p.was);
    const int mode = stops_mode();
    if (!p.had || !mode || *title(kMissionRva) || !(mode == 1 || p.key) || rd<std::uint32_t>(waypoint_icon(), kMapIconHandle) == hover)
        return;
    p.kind = stops.size() < kStopMost ? Press::Add : Press::Full;
    if (p.kind == Press::Full)
        cursor[kCursorPick] = 0;
}

// And after it.
void after_map()
{
    Press& p = g_press;
    const bool ended = g_end_deleted;
    g_end_deleted = false;
    if (ended) { // the player took the waypoint away: the last stop is the end then
        p = {};
        if (!*title(kMissionRva))
            end_at_last_stop();
        return;
    }
    const bool pressed = p.kind != Press::Plain || p.had;
    if (pressed && p.kind != Press::Remove && p.kind != Press::Full && g_cursor[kCursorPick]) { // the game is not ready for it yet
        p.waiting = true;
        return;
    }
    const Press done = p;
    p = {};
    if (pressed) {
        constexpr const char* kPressed[] = {"for the waypoint", "on a stop", "for a stop", "for a stop, no room"};
        log("stops: a click on the map, %s%s", kPressed[done.kind], done.fit ? ", held" : "");
    }
    if (done.kind == Press::Remove) {
        drop_stops([&](const Stop& s) { return s.handle == done.stop; });
        route_changed();
        log("stops: one taken off the route on the map");
    } else if (done.kind == Press::Full) {
        log("stops: %zu is the most", kStopMost);
    } else if (Place is; pressed && waypoint_place(is) && apart(is.at, done.was.at) >= 1.0f) {
        if (done.kind == Press::Plain) { // an ordinary click with "T held": a new route
            clear_stops();
            return;
        }
        const Stop s = make_stop(done.was, stops_now());
        if (!s.handle) {
            log("stops: the game made no pin");
            return;
        }
        std::size_t count = 0;
        {
            const Locked hold(g_route_lock);
            g_stops.push_back(s);
            g_end = is;
            count = g_stops.size();
        }
        route_changed();
        log("stops: %zu on the route", count);
        if (done.fit)
            fit_last();
    }
}

void map_rest() // what the tick does otherwise: it stands still while the map is open
{
    take_answer();
    obey();
    measure_nearest();
    dress_icons();
}

void map_step(void (*what)())
{
    if (g_stops_dead || safely(what))
        return;
    g_stops_dead = true;
    g_stops_state = kStopsOff;
    log("stops: a fault in the map's code: no stops until the game restarts");
}

void GAMEAPI map_update_hook(std::uint8_t* cursor)
{
    while (!g_map_update)
        _mm_pause();
    g_map_seen = GetTickCount64();
    g_cursor = cursor;
    map_step(&before_map);
    g_map_update(cursor);
    map_step(&after_map);
    map_step(&map_rest);
}

bool install_icons()
{
    return std::all_of(std::begin(kIconCode), std::end(kIconCode), [](const Code& c) { return is_function(c.rva, c.bytes, c.count); });
}
bool install_stops()
{
    if (!is_code(kMapUpdate.rva, kMapUpdate.bytes, kMapUpdate.count) || !is_code(kMapClear.rva, kMapClear.bytes, kMapClear.count))
        return false;
    if (!patch_call(kMapClearRva, kClearWaypointRva, reinterpret_cast<void*>(&map_clear_hook)))
        return false;
    g_map_update = reinterpret_cast<MapUpdate>(native_hook::detour(g_base + kMapUpdateRva, kMapUpdate.count, fnv(kMapUpdate.bytes, kMapUpdate.count), reinterpret_cast<void*>(&map_update_hook)));
    return g_map_update != nullptr;
}

// --- each tick ---

bool g_end_left = false; // the player has been away from the waypoint since it was set

// Four times a second while driving or walking: the stops passed go, and all of them when their waypoint does.
void stops_step()
{
    static std::uint64_t next = 0, lost = 0, past_end = 0, clear = 0;
    static bool arrived = false;
    static Point end_was;
    const std::uint64_t now = GetTickCount64();
    if (now < next)
        return;
    next = now + 250;
    Call me, where;
    g_me_known = false;
    if (!me.run(n_player_ped) || !(me.returns[0] | me.returns[1]))
        return;
    where.push_u64(me.returns[0]); // an entity handle is two cells
    where.push_u64(me.returns[1]);
    where.push_u64(0);
    if (!where.run(n_coords))
        return;
    std::memcpy(&g_me.x, &where.returns[0], 8);
    std::memcpy(&g_me.z, &where.returns[1], 4);
    g_me_known = std::isfinite(g_me.x) && std::isfinite(g_me.y);
    if (!g_me_known)
        return;

    take_answer();
    obey();
    measure_nearest();

    const bool script = scripted();
    if (script)
        clear = 0;
    else if (!clear)
        clear = now;
    if (g_route_left && clear && now - clear >= 3000) { // the route set during a mission was the game's: ours now
        g_route_left = false;
        route_changed();
    }

    std::vector<Stop> stops = stops_now();
    if (stops.empty()) {
        lost = 0;
        return;
    }
    if (!stops_mode()) {
        clear_stops();
        return;
    }
    // What the game took away: a pin with another savegame, or its own icon, which gets a pin instead.
    for (Stop& s : stops)
        if (s.on_icon && !icon_of(s.handle) && waypoint_icon()) {
            const Stop pin = make_stop({s.at, 0}, {});
            const Locked hold(g_route_lock);
            for (Stop& o : g_stops)
                if (o.handle == s.handle)
                    o.handle = pin.handle, o.on_icon = false;
        }
    drop_stops([](const Stop& s) { return !icon_of(s.handle); });
    dress_icons();

    // Passed: near enough, or as near as the road goes and driving away again. A later stop reached before its
    // turn is done too, once the player has been away from it, and the route goes on past the others.
    bool passed = false, early = false;
    Place end;
    {
        const Locked hold(g_route_lock);
        std::vector<Stop> kept;
        for (std::size_t i = 0; i < g_stops.size(); ++i) {
            Stop& s = g_stops[i];
            const float d = apart(s.at, g_me), close = (std::max)(40.0f, s.road + 30.0f);
            if (d > (std::max)(100.0f, close + 60.0f))
                s.away = true;
            bool done = false;
            if (i == 0) {
                s.closest = (std::min)(s.closest, d);
                done = passed = d < close || (s.closest < s.road + 70.0f && d > s.closest + 50.0f);
            } else {
                done = s.away && d < close;
                early = early || done;
            }
            if (!done)
                kept.push_back(s);
            else
                stops[i].number = -1;
        }
        g_stops.swap(kept);
        end = g_end;
    }
    for (const Stop& s : stops)
        if (s.number < 0)
            drop_pin(s);
    if (passed || early)
        log("stops: one %s, %zu to go", passed ? "passed" : "reached before its turn", stops_now().size());
    if (early || (passed && g_route_partial)) // or there is room now for those left out
        route_changed();
    if (stops_now().empty())
        return;

    // The waypoint they lead to.
    Place is;
    const bool there = waypoint_place(is), moved = there && apart(is.at, end.at) > 50.0f;
    const float left = apart(g_me, end.at);
    if (apart(end.at, end_was) > 1.0f)
        end_was = end.at, g_end_left = false;
    if (g_passes_end)
        past_end = now;
    if (there && !moved) {
        lost = 0;
        if (left > 100.0f)
            g_end_left = true;
        else if (g_passes_end)
            g_end_left = false;
        else if (g_end_left && left < 40.0f && !script) // driving past it is not always enough for the game to take it away
            end_at_last_stop();
        return;
    }
    if (!lost) {
        lost = now;
        arrived = !there && left < 100.0f;
    }
    if (arrived && script)
        return;
    if (arrived && past_end && past_end + 5000 > lost) { // taken away while the route only passes: back, once far enough for it to stay
        if (left < 60.0f)
            return;
        past_end = 0;
        put_waypoint(end);
        route_changed();
        log("stops: past the end on the way to a stop, it stays the end");
    } else if (arrived && now - lost >= 500) {
        end_at_last_stop();
    } else if (now - lost >= 1500) {
        log("stops: the waypoint is gone, and they with it");
        clear_stops();
        lost = 0;
    }
}

// A test driven from outside: "test_route = X Y X Y ..." in the settings makes that the route, once per change of the line.
void test_route()
{
    static std::uint32_t read = 0;
    static std::wstring was;
    const std::uint32_t generation = ini_generation();
    if (generation == read)
        return;
    read = generation;
    wchar_t now[256];
    GetPrivateProfileStringW(L"x3gps", L"test_route", L"", now, 256, g_ini.c_str());
    if (was == now)
        return;
    was = now;
    std::vector<Place> places;
    const wchar_t* rest = now;
    for (float x = 0.0f, y = 0.0f; std::swscanf(rest, L"%f %f", &x, &y) == 2;) {
        places.push_back({{x, y, 0.0f}, 0});
        for (int word = 0; word < 2; ++word) {
            while (*rest == L' ')
                ++rest;
            while (*rest && *rest != L' ')
                ++rest;
        }
    }
    log("test route: %zu places", places.size());
    set_route(places);
}

void stops_all()
{
    test_route();
    stops_step();
}
void stops_tick()
{
    if (g_icons_work)
        map_step(&stops_all);
}

// True when the route has to be planned again for what changed: once for each change, and only when the search
// a new waypoint brings anyway has not taken it in.
bool replan_wanted()
{
    static std::uint32_t asked = 1;
    const std::uint32_t now = g_route_version;
    if (!g_route_works || now == g_planned_version || now == asked || GetTickCount64() - g_route_changed < 400)
        return false;
    asked = now;
    return true;
}
