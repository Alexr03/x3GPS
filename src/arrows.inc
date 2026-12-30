// x3GPS's route arrows: the game's own race chevrons, laid on the road along the waypoint's route,
// or along a mission's when there is no waypoint. With them what else follows from the route ahead: a
// bigger chevron floating over each turn, the vehicle's own turn signals, and the spoken directions (talk.inc).
// Not a header: x3gps.cpp includes this inside its namespace, after its natives.
//
// How the game's icons work is from Route Arrows by SpysyWeeb (MIT,
// https://github.com/SpysyWeeb/route-arrows, commit 4746dbd): the icon slots and the five functions
// on them, the chevron kinds and where their colour names lie, the colour names themselves, where
// the route's points are, and the chevron's measures. The code is x3GPS's own.
//
// Built to cost little. An arrow is made once and then lies where it is in the world: nothing
// slides, so a tick in which no arrow comes into reach or is passed calls nothing in the game but
// the pulses due (one arrow in ten, ten times a second). The route is looked at 15 times a second,
// only its part within reach, and each arrow is looked for only where it was last. At most
// kLayPerTick arrows are made in one tick.

// The GPS manager's route slots, one after another: slot 0 is the waypoint's, slot 1 a mission's (its
// use and the size and kind of a slot are from Route Arrows too). A slot's point count, its points,
// four floats each, and how its route is planned: through a list of points is a race's course.
constexpr std::uint32_t kGpsPtrRva = 0x7BC7E88, kGpsManagerRva = 0x7457D40;
constexpr std::size_t kGpsSlots = 0x30, kGpsCount = 0x10, kGpsPoints = 0xA0;
constexpr std::size_t kGpsSlotSize = 0x2FB90, kGpsKind = 0x2F990;
constexpr std::uint8_t kGpsThroughPoints = 3;
constexpr std::int32_t kGpsMost = 2559;
constexpr int kMissionSlot = 1;

// The game's own directions for a slot's route: how many there are and a pointer to them, 16 bytes each.
// That they are there, and what the kinds and sides mean, is from GPS HUD by garuspl
// (https://github.com/garuspl/gta6-gps-hud), seen in the game there. The title's code that drops the
// points driven past (RVA 0x2A7BCE6) shows the first two numbers: the route point where the direction
// begins, counted down with the points dropped, and how many points it covers.
constexpr std::size_t kGpsTurnCount = 0x84, kGpsTurnList = 0x88;
struct GpsTurn {
    std::uint32_t point, points, kind, side;
};
static_assert(sizeof(GpsTurn) == 16);
constexpr std::uint32_t kGpsStraight = 0, kGpsKeep = 3, kGpsArrive = 7; // 2, 4 and 5 are turns, 6 a U-turn
constexpr std::uint32_t kGpsRight = 1, kGpsLeft = 2;
constexpr std::uint32_t kGpsTurnsMost = 64;

// The game's icons: 128 slots, of which the game's own races and markers are left kIconSpare.
constexpr std::uint32_t kIconSlotsRva = 0x914B7E0, kIconFreeRva = 0x914B3D0, kIconsInUseRva = 0x914B5D8;
constexpr int kIconSlots = 128, kIconSpare = 32;
constexpr std::size_t kIconSlot = 0x150, kIconPlace = 0x120; // a slot: its definition first (null: free), its place
constexpr std::uint32_t kIconCreateRva = 0x39F9760, // int (const IconDesc*): the slot, or -1
                        kIconNumberRva = 0x39F9E60, // void (int slot, float size, int part)
                        kIconStateRva = 0x39F4780,  // void (int slot, const IconStates*)
                        kIconRemoveRva = 0x39F4620, // void (int slot, bool later, u32 exit state, bool free the slot)
                        kIconFadeRva = 0x39FA040;   // void (int slot, float strength)
// One instruction inside each of the five, the one that loads the icons' lock: checked before the first call.
struct IconSig {
    std::uint32_t rva;
    std::uint8_t bytes[7];
};
constexpr IconSig kIconSigs[] = {
    {0x39F9786, {0x48, 0x8D, 0x0D, 0x63, 0x70, 0x76, 0x05}}, {0x39F9E78, {0x48, 0x8D, 0x0D, 0x71, 0x69, 0x76, 0x05}},
    {0x39F4792, {0x48, 0x8D, 0x0D, 0x57, 0xC0, 0x76, 0x05}}, {0x39F4630, {0x48, 0x8D, 0x0D, 0xB9, 0xC1, 0x76, 0x05}},
    {0x39FA04D, {0x48, 0x8D, 0x0D, 0x9C, 0x67, 0x76, 0x05}},
};
constexpr std::uint32_t kRaceChevron = 0xC7928B7E; // the kind a race's rows are made of: never written
constexpr std::uint32_t kOurChevron = 0x6538C6CC;  // the same chevron with data of its own, which the game was not seen to use
constexpr std::uint32_t kStateShown = 0xB68B7FF0, kStatePulse = 0x622421C8;
struct IconDesc { // what create reads: the model's x (the way it points), y (up from the road), z (its width), its place
    std::uint32_t kind, pad[3];
    float x[4], y[4], z[4], at[4];
};
static_assert(sizeof(IconDesc) == 0x50);
struct IconStates {
    std::uint32_t room, count;
    const std::uint32_t* names;
    std::uint8_t flag;
};

// A kind's data, from the table of kinds: 16 bytes a kind (name, definition). A definition has its part
// count at +0xC and its parts at +0x10; a part its states at +0x48 (16 bytes each, the tracks at +8)
// and their count at +0x50; a state nine tracks of 16 bytes (key count +4, keys +8), of which 0 is the
// kick and 5 and 6 are colours; a key is 0x18 bytes, with two colour names at +0x10 and +0x14, or the
// kick's value at +0x10.
constexpr std::uint32_t kIconKindsRva = 0x914B398, kIconKindCountRva = 0x914B3A0;
constexpr int kNameSpots = 12, kKickSpots = 2;
// The kick throws a chevron a quarter of a metre back at each pulse; the race's kind has 0 there.
constexpr std::uint32_t kKickGame = 0x3E800000, kKickNone = 0;
// Colours are names in the game's colour table (so they follow its colour-blind settings): the
// base, the light and the flash. In the order of the menu's kArrowColours.
constexpr std::uint32_t kArrowColours[][3] = {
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
// Which of the three each of the kind's 12 names is, in the order the walk finds them.
constexpr std::uint8_t kNamePlaces[kNameSpots] = {1, 0, 1, 0, 0, 2, 1, 0, 0, 0, 1, 0};

constexpr std::uint32_t n_ground = 0x03E85910, // MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD
                        n_speed = 0x03C0A900,  // ENTITY::GET_ENTITY_SPEED
                        n_indicator = 0x04A938A0; // VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS (vehicle, left, on)

constexpr int kArrowMost = 67;       // of the game's icons
constexpr int kLineMost = 384;       // route points read
constexpr int kLayPerTick = 4;
constexpr float kArrowSize = 2.0f;   // about 1.4 m wide, at 100%
constexpr float kHalfThick = 0.043f; // half the chevron's thin side at size 1
constexpr float kFirst = 8.0f;       // metres ahead of the car where the arrows begin
constexpr float kGone = 3.0f;        // an arrow this near is passed
constexpr float kFadeOver = 8.0f;    // and fades out over this much before that
constexpr float kOffLine = 0.75f;    // an arrow this far from the route's line is no longer on the route
constexpr float kSmooth = 5.0f;      // an arrow's place and direction are taken over this much of the line either way
constexpr float kProbeAbove = 2.0f, kGroundWithin = 3.0f; // a ground hit further from the route's height is a bridge or a roof
constexpr float kNoGroundLift = 0.2f;
constexpr int kFull = 8;             // strength steps
constexpr int kFarSteps = 12;        // an arrow far ahead gains strength in this many steps as the car comes nearer:
constexpr float kFarFrom = 0.25f, kFarLeast = 0.2f; // whole up to this share of the reach, this strong at its end
constexpr int kShowAll = 0, kShowFewer = 1, kShowTurns = 2; // where arrows lie: everywhere, fewer on straights, near turns
constexpr float kNearBefore = 60.0f, kNearAfter = 15.0f;    // metres before and after a turn that are near it
constexpr float kFewer = 4.0f;       // on a straight, one arrow where there would be this many
constexpr std::uint64_t kStoppedMs = 10000;
// The game empties a slot for a moment when it plans that route anew: the arrows wait this long before
// they leave the waypoint's route for a mission's, and before a mission's route counts as gone.
constexpr std::uint64_t kOwnHeldMs = 2000, kMissionHeldMs = 750;
constexpr float kMissionNear = 50.0f; // a mission's route further than this from the car is not one to follow yet

constexpr int kSignMost = 3;         // chevrons over turns at one time
constexpr float kSignReach = 150.0f; // metres ahead of the car
constexpr float kSignSize = 5.0f;    // about 3.5 m wide
constexpr float kSignHeight = 5.0f;  // above the road
constexpr float kTurnReach = 230.0f; // turns are looked for this far along the line, which may begin 80 m behind the car
constexpr float kBendOver = 15.0f;   // a bend is measured over this much of the line either way
constexpr float kBendTold = 25.0f;   // degrees that make a turn where the game has a direction,
constexpr float kBendAlone = 50.0f;  // and where it has none: tighter than a road bends
constexpr float kToldBefore = 45.0f; // a direction is for the bend within this much after where it begins
constexpr float kForkBefore = 30.0f, kForkAfter = 40.0f; // a fork's bend is measured over a longer stretch,
constexpr float kBendFork = 10.0f;   // and this many degrees to its side make it one
constexpr float kSameTurn = 6.0f;    // a bend broken for less than this is one turn
constexpr float kSignKept = 30.0f;   // a sign this near stays though its bend is no longer whole on the line
constexpr float kSignalSeconds = 4.0f, kSignalLeast = 30.0f, kSignalMost = 150.0f; // when to signal, in seconds and metres before a turn
constexpr float kTurnDone = 15.0f;   // the signal stays on until the car is this far from the turn
constexpr float kOffRoute = 25.0f;   // no signals this far from the route

struct ArrowSet {
    bool on = true, line = false, pulse = true, mission = true, signs = true, signals = true, chime = true;
    int colour = 7, mission_colour = 9, spacing = 5, reach = 200, voice = 1, volume = 20;
    int opacity = 100, size = 100, show = kShowAll; // the first two in percent
    bool far_fade = false;
};
struct Arrow {
    int slot = -1;  // the game's icon slot; -1: the record is free
    float at[3]{};  // where the icon was made: a slot holding anything else is no longer ours
    Point anchor;   // on the route's own line
    Point pos;      // where it lies, before the ground: for laying it again once the road has loaded
    float dx = 0.0f, dy = 0.0f;
    float ahead = 0.0f; // metres ahead of the car, at the last look
    bool grounded = false;
    std::uint8_t phase = 0, shown = 0; // shown: the strength the game was told, in percent
    int side = 0; // a sign's: which way its turn goes
};
struct Turn {
    Point at;       // the middle of its bend; for a keep, where the fork begins
    float s = 0.0f; // that, in metres along the line
    int side = 0;   // 1 left, -1 right
    bool keep = false; // keep to that side (a fork, an exit), not a turn
    float angle = 0.0f; // how much it turns, in degrees
};
struct Signal {
    int side = 0; // what to signal: 1 left, -1 right, 0 nothing
    Point at;     // the turn it is for
};
struct Want {
    Point anchor, pos;
    float dx, dy, ahead;
};

ArrowSet g_set;
Arrow g_arrows[kArrowMost], g_signs[kSignMost];
Turn g_turns[kGpsTurnsMost]; // the turns on the part of the route read, nearest first
int g_turn_n = 0;
float g_turn_reach = kTurnReach; // further while the directions are spoken
bool g_line_whole = false;       // the part of the route read reaches its end
Signal g_signal;
int g_signalled = 0;             // the side whose indicator is on now
std::uint64_t g_signalled_on[2]{}; // and the vehicle it is on
std::uint64_t g_signalled_at = 0;
bool g_signals_dead = false;
Want g_wants[kArrowMost];
int g_want_n = 0, g_want_next = 0;
Point g_line[kLineMost];
float g_line_at[kLineMost]; // metres along the line from its first point
int g_line_n = 0;
bool g_arrows_dead = false, g_arrows_live = false, g_driving = false, g_route = false, g_pending = false;
int g_colour = -2;                         // the colour the kind holds: -1 the game's, -2 not looked at yet
std::uint32_t* g_names[kNameSpots] = {};   // where our kind's colour names and kicks are, once found
std::uint32_t* g_kicks[kKickSpots] = {};
std::uint32_t g_names_was[kNameSpots] = {};
int g_strength = 0, g_target = 0, g_serial = 0, g_reground = 0, g_arrows_out = 0;
std::uint64_t g_set_read = 0, g_looked = 0, g_state_read = 0, g_layout_at = 0, g_still_since = 0, g_pulse_step = 0,
              g_reground_at = 0;
Point g_layout_car, g_still_at;
int g_follow = kWaypointSlot; // the slot whose route the arrows lie along
std::uint64_t g_own_held = 0, g_mission_held = 0; // when each was last seen to hold a route

float flat(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

// --- the route's line ---

// Where route slot `slot` is, or null. The game's memory, as below.
std::uint8_t* route_slot(int slot)
{
    auto* manager = *reinterpret_cast<std::uint8_t**>(g_base + kGpsPtrRva);
    if (manager != reinterpret_cast<std::uint8_t*>(g_base + kGpsManagerRva))
        return nullptr;
    auto* first = *reinterpret_cast<std::uint8_t**>(manager + kGpsSlots);
    return first ? first + slot * kGpsSlotSize : nullptr;
}

// The place `s` metres along the line.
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

// How much the line turns at `s`, in degrees, left positive: from the way it runs over the `before` metres
// up to there to the way it runs over the `after` metres from there. 0 where the line is too short to say.
float bend(float s, float before, float after)
{
    const Point a = line_point(s - before), b = line_point(s), c = line_point(s + after);
    const float ix = b.x - a.x, iy = b.y - a.y, ox = c.x - b.x, oy = c.y - b.y;
    if (std::hypot(ix, iy) < 3.0f || std::hypot(ox, oy) < 3.0f)
        return 0.0f;
    return std::atan2(ix * oy - iy * ox, ix * ox + iy * oy) * 57.29578f;
}

// The turns of the route just read into g_line. Its shape says where they are: every stretch that bends
// enough is one turn, in the middle of the bend. The game's own directions say where a junction is: near
// one a smaller bend counts. By themselves they are no measure: they name forks the route goes straight
// through, leave out some turns, and begin before the bend.
void find_turns(const GpsTurn* list, std::uint32_t count)
{
    g_turn_n = 0;
    if (g_line_n < 2)
        return;
    Turn told[kGpsTurnsMost]; // the game's, where they begin
    int told_n = 0;
    for (std::uint32_t i = 0; list && count <= kGpsTurnsMost && i < count; ++i) {
        const GpsTurn t = list[i];
        if (t.point < static_cast<std::uint32_t>(g_line_n) && t.kind != kGpsStraight && t.kind < kGpsArrive
            && (t.side == kGpsLeft || t.side == kGpsRight))
            told[told_n++] = {g_line[t.point], g_line_at[t.point], t.side == kGpsLeft ? 1 : -1, t.kind == kGpsKeep};
    }
    const float last = (std::min)(g_line_at[g_line_n - 1], g_turn_reach);
    float sum = 0.0f, weight = 0.0f, tail = 0.0f; // the bend being walked through, and where it was last seen
    for (float s = kBendOver; s <= last; s += 2.0f) {
        const float angle = bend(s, kBendOver, kBendOver), much = std::fabs(angle);
        if (much < kBendTold)
            continue;
        const Turn* by = std::find_if(told, told + told_n, [&](const Turn& t) { return s > t.s - kBendOver && s < t.s + kToldBefore; });
        const bool is_told = by < told + told_n, same = g_turn_n && s - tail < kSameTurn;
        if (!is_told && !same && much < kBendAlone)
            continue;
        int side = angle > 0.0f ? 1 : -1;
        if (much > 150.0f) // back the way it came: the shape does not say which side
            side = same ? g_turns[g_turn_n - 1].side : is_told ? by->side : side;
        if (!same || side != g_turns[g_turn_n - 1].side) {
            if (g_turn_n == static_cast<int>(kGpsTurnsMost))
                break;
            g_turns[g_turn_n++] = {{}, s, side, false};
            sum = weight = 0.0f;
        }
        Turn& turn = g_turns[g_turn_n - 1];
        sum += s * much, weight += much, tail = s;
        turn.s = sum / weight;
        turn.at = line_point(turn.s);
        turn.angle = (std::max)(turn.angle, much);
    }
    // The forks and exits where the route does leave the way it was going, but too gently for a turn.
    const int bends = g_turn_n;
    for (int i = 0; i < told_n && g_turn_n < static_cast<int>(kGpsTurnsMost); ++i) {
        Turn t = told[i];
        t.angle = bend(t.s, kForkBefore, kForkAfter) * static_cast<float>(t.side);
        if (!t.keep || t.s > last || t.angle < kBendFork
            || std::any_of(g_turns, g_turns + bends, [&](const Turn& e) { return e.s > t.s - kBendOver && e.s < t.s + kToldBefore; }))
            continue;
        g_turns[g_turn_n++] = t;
    }
    std::sort(g_turns, g_turns + g_turn_n, [](const Turn& a, const Turn& b) { return a.s < b.s; });
}

bool same_turn(const Turn& t, int side, Point at) { return t.side == side && flat(t.at, at) < 15.0f; }

// What to signal, the car being `here` metres along the line and `off` from it. Kept through the turn, and
// kept when the car slows down before it.
void choose_signal(Signal& now, Point car, float here, float off, float speed)
{
    const Turn* next = nullptr;
    for (int i = 0; i < g_turn_n && !next; ++i)
        if (g_turns[i].s >= here)
            next = &g_turns[i];
    const bool coming = next && now.side && same_turn(*next, now.side, now.at);
    if (off > kOffRoute) {
        now.side = 0;
    } else if (!coming && !(now.side && flat(car, now.at) < kTurnDone)) {
        const float reach = std::clamp(speed * kSignalSeconds, kSignalLeast, kSignalMost);
        now.side = 0;
        if (next && next->s - here <= reach)
            now = {next->side, next->at};
    }
}

// The followed route as far as `reach` metres, and its turns: the game's memory, so the caller is under a guard.
bool read_line(float reach)
{
    g_line_n = g_turn_n = 0;
    g_line_whole = false;
    const std::uint8_t* slot = route_slot(g_follow);
    if (!slot)
        return false;
    const std::int32_t count = *reinterpret_cast<const std::int32_t*>(slot + kGpsCount);
    if (count < 2 || count > kGpsMost)
        return false;
    const float* points = reinterpret_cast<const float*>(slot + kGpsPoints);
    for (int i = 0; i < count && i < kLineMost; ++i) {
        const Point p{points[i * 4], points[i * 4 + 1], points[i * 4 + 2]};
        if (!(std::fabs(p.x) < 1e5f && std::fabs(p.y) < 1e5f && std::fabs(p.z) < 1e4f)) // false for NaN too
            return false; // the game is writing it
        g_line[i] = p;
        g_line_at[i] = i ? g_line_at[i - 1] + std::hypot(p.x - g_line[i - 1].x, p.y - g_line[i - 1].y, p.z - g_line[i - 1].z) : 0.0f;
        g_line_n = i + 1;
        g_line_whole = g_line_n == count;
        if (g_line_at[i] > reach)
            break;
    }
    find_turns(*reinterpret_cast<const GpsTurn* const*>(slot + kGpsTurnList), *reinterpret_cast<const std::uint32_t*>(slot + kGpsTurnCount));
    return g_line_n >= 2;
}

// How far along the line the place nearest `q` is, looking only from `least` to `most` metres along
// and only at the line within 4 m of q's height (a road over the road is another place). `off` is
// how far from the line q is, flat; huge when nothing was looked at.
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

// --- the spoken directions ---

#include "talk.inc"
Talk g_talk;

void say(Words words, float speed)
{
    // At volume 0 the talk goes on unheard, so that nothing is told over again when it is turned up.
    if (words.clip < 0 || !g_set.volume || (words.clip == kClipChime && !g_set.chime))
        return;
    voice_say(g_set.voice, g_set.volume, words.clip, words.then);
    log("voice: clip %d%s, at %.0f m/s", words.clip, words.then < 0 ? "" : " and what follows it", speed);
}

// --- how the arrows look and where they lie ---

float arrow_size() { return kArrowSize * static_cast<float>(g_set.size) / 100.0f; }

// How strong an arrow `ahead` metres from the car is, in percent; `near_step` (of kFull) is how far it has
// faded as the car reaches it. In steps, so that few arrows change in one tick.
int strength_at(float ahead, int near_step, bool on_road)
{
    const int step = (std::min)(near_step, g_strength);
    if (step <= 0)
        return 0;
    float part = static_cast<float>(step * g_set.opacity) / kFull;
    if (on_road && g_set.far_fade) {
        const float far_off = std::clamp((ahead / static_cast<float>(g_set.reach) - kFarFrom) / (1.0f - kFarFrom), 0.0f, 1.0f);
        part *= 1.0f - (1.0f - kFarLeast) * std::floor(far_off * kFarSteps) / kFarSteps;
    }
    return (std::max)(1, static_cast<int>(std::lround(part)));
}

// Whether an arrow is wanted `s` metres along the line, the ones in `held` lying or wanted already.
bool wanted_at(float s, float spacing, const float* held, int held_n)
{
    const bool near_turn = g_set.show == kShowAll
        || std::any_of(g_turns, g_turns + g_turn_n, [&](const Turn& t) { return s > t.s - kNearBefore && s < t.s + kNearAfter; });
    if (!near_turn && g_set.show == kShowTurns)
        return false;
    const float room = near_turn ? spacing * 0.5f : spacing * (kFewer - 0.1f);
    return std::none_of(held, held + held_n, [&](float at) { return std::fabs(at - s) < room; });
}

// --- the game's icons ---

// Natives new to x3GPS with the arrows: one that faults ends the arrows, not the routing.
bool arrow_native(std::uint32_t native, Call& c)
{
    Frame frame{c.args, c.returns, c.count, 0};
    if (guarded(g_base + native, &frame))
        return true;
    g_arrows_dead = true;
    log("arrows: the native at %x faulted: no arrows until the game restarts", native);
    return false;
}

std::uint8_t* icon_slot(int slot) { return reinterpret_cast<std::uint8_t*>(g_base + kIconSlotsRva + slot * kIconSlot); }

// The slot still holds the icon we made. The game empties its icons at a new session and gives the
// slots to its own, which must not be touched.
bool ours(const Arrow& a)
{
    if (a.slot < 0 || a.slot >= kIconSlots || !*reinterpret_cast<void**>(icon_slot(a.slot)))
        return false;
    const float* held = reinterpret_cast<const float*>(icon_slot(a.slot) + kIconPlace);
    return std::fabs(held[0] - a.at[0]) < 0.01f && std::fabs(held[1] - a.at[1]) < 0.01f && std::fabs(held[2] - a.at[2]) < 0.01f;
}

void take(Arrow& a)
{
    if (a.slot < 0)
        return;
    if (ours(a))
        reinterpret_cast<void (*)(int, std::uint8_t, std::uint32_t, std::uint8_t)>(g_base + kIconRemoveRva)(a.slot, 0, 0, 1);
    a.slot = -1;
    --g_arrows_out;
}

void drop_line();
void clear_arrows()
{
    for (Arrow& a : g_arrows)
        take(a);
    for (Arrow& a : g_signs)
        take(a);
    g_want_n = g_want_next = 0;
    drop_line();
}

// The road under `p`: its height, and how much it rises per metre along (dx, dy) and to the right of it.
bool ground_under(Point p, float dx, float dy, float& z, float& along, float& across)
{
    alignas(16) float found[4] = {};
    alignas(16) float normal[8] = {};
    Call c;
    c.push_point({p.x, p.y, p.z + kProbeAbove});
    c.push_u64(reinterpret_cast<std::uint64_t>(found));
    c.push_u64(reinterpret_cast<std::uint64_t>(normal));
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

bool icon_to_spare()
{
    return !(*reinterpret_cast<std::uint32_t*>(g_base + kIconFreeRva) >= static_cast<std::uint32_t>(kIconSlots)
        || *reinterpret_cast<std::uint32_t*>(g_base + kIconsInUseRva) >= static_cast<std::uint32_t>(kIconSlots - kIconSpare));
}

// Has the game make the chevron `d`, for the record `a`: d's x, y and place are set, its z follows from them.
bool make(Arrow& a, IconDesc& d, float size)
{
    d.kind = kOurChevron;
    d.z[0] = d.x[1] * d.y[2] - d.x[2] * d.y[1], d.z[1] = d.x[2] * d.y[0] - d.x[0] * d.y[2], d.z[2] = d.x[0] * d.y[1] - d.x[1] * d.y[0];
    d.at[3] = d.at[0]; // the game's own requests repeat x in the fourth place
    const int slot = reinterpret_cast<int (*)(const IconDesc*)>(g_base + kIconCreateRva)(&d);
    if (slot < 0 || slot >= kIconSlots)
        return false;
    const std::uint32_t state = kStateShown;
    const IconStates list{1, 1, &state, 0};
    reinterpret_cast<void (*)(int, const IconStates*)>(g_base + kIconStateRva)(slot, &list);
    reinterpret_cast<void (*)(int, float, int)>(g_base + kIconNumberRva)(slot, size, 0);
    a.slot = slot;
    a.at[0] = d.at[0], a.at[1] = d.at[1], a.at[2] = d.at[2];
    a.shown = 100;
    ++g_arrows_out;
    return true;
}

// Which way the sign over `t` points (x) and faces (y). It stands upright, facing the way the route comes
// in, and points to the turn's side, or half up to it for a keep left or right. False when the line has
// no direction there.
bool pose_sign(const Turn& t, IconDesc& d)
{
    const float in = t.keep ? t.s : (std::max)(t.s - kBendOver, kBendOver); // before the bend itself
    const Point before = line_point(in - kBendOver), on = line_point(in);
    const float dx = on.x - before.x, dy = on.y - before.y, length = std::hypot(dx, dy);
    if (length < 1.0f)
        return false;
    const float side = static_cast<float>(t.side) * (t.keep ? 0.70710678f : 1.0f) / length;
    d.x[0] = -dy * side, d.x[1] = dx * side, d.x[2] = t.keep ? 0.70710678f : 0.0f;
    d.y[0] = -dx / length, d.y[1] = -dy / length, d.y[2] = 0.0f;
    return true;
}

bool lay_sign(Arrow& a, const Turn& t)
{
    alignas(16) IconDesc d{};
    if (!icon_to_spare() || !pose_sign(t, d))
        return false;
    float z = t.at.z, along = 0.0f, across = 0.0f;
    ground_under(t.at, 1.0f, 0.0f, z, along, across); // no road loaded there yet: the route's own height
    if (g_arrows_dead)
        return false;
    d.at[0] = t.at.x, d.at[1] = t.at.y, d.at[2] = z + kSignHeight;
    a.anchor = t.at;
    a.side = t.side;
    return make(a, d, kSignSize);
}

// Makes the chevron of `a` from its pos and direction. False when the game has none to spare.
bool lay(Arrow& a)
{
    if (!icon_to_spare())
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
    d.x[0] = a.dx * c, d.x[1] = a.dy * c, d.x[2] = along * c; // along the road
    d.y[0] = (-a.dx * along - a.dy * across) * l, d.y[1] = (a.dx * across - a.dy * along) * l, d.y[2] = l; // the road's normal
    d.at[0] = a.pos.x;
    d.at[1] = a.pos.y;
    d.at[2] = z + 0.03f + kHalfThick * arrow_size() / l; // its underside just clear of the road
    return make(a, d, arrow_size());
}

// --- the colour ---

// Where a kind's 12 colour names and 2 kicks are. False when its data is not as it was read.
bool kind_spots(std::uint32_t kind, std::uint32_t** names, std::uint32_t** kicks)
{
    auto* table = *reinterpret_cast<std::uint8_t**>(g_base + kIconKindsRva);
    const std::uint16_t kinds = *reinterpret_cast<std::uint16_t*>(g_base + kIconKindCountRva);
    std::uint8_t* def = nullptr;
    for (int i = 0; table && kinds <= 64 && i < kinds && !def; ++i)
        if (*reinterpret_cast<std::uint32_t*>(table + i * 0x10) == kind)
            def = *reinterpret_cast<std::uint8_t**>(table + i * 0x10 + 8);
    if (!def || *reinterpret_cast<std::uint32_t*>(def + 0xC) != 1)
        return false;
    auto** parts = *reinterpret_cast<std::uint8_t***>(def + 0x10);
    std::uint8_t* part = parts ? *parts : nullptr;
    std::uint8_t* states = part ? *reinterpret_cast<std::uint8_t**>(part + 0x48) : nullptr;
    const std::uint16_t state_count = part ? *reinterpret_cast<std::uint16_t*>(part + 0x50) : 0;
    if (!states || state_count > 16)
        return false;
    int n = 0, k = 0;
    for (int s = 0; s < state_count; ++s) {
        auto* tracks = *reinterpret_cast<std::uint8_t**>(states + s * 0x10 + 8);
        if (!tracks)
            return false;
        for (const int track : {0, 5, 6}) {
            const std::uint32_t keys = *reinterpret_cast<std::uint32_t*>(tracks + track * 0x10 + 4);
            auto* key = *reinterpret_cast<std::uint8_t**>(tracks + track * 0x10 + 8);
            if (keys > 8 || (keys && !key))
                return false;
            for (std::uint32_t i = 0; i < keys; ++i, key += 0x18) {
                if (track ? n + 2 > kNameSpots : k + 1 > kKickSpots)
                    return false;
                if (track) {
                    names[n++] = reinterpret_cast<std::uint32_t*>(key + 0x10);
                    names[n++] = reinterpret_cast<std::uint32_t*>(key + 0x14);
                } else {
                    kicks[k++] = reinterpret_cast<std::uint32_t*>(key + 0x10);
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
        std::uint32_t* race_names[kNameSpots];
        std::uint32_t* race_kicks[kKickSpots];
        bool good = kind_spots(kOurChevron, g_names, g_kicks) && kind_spots(kRaceChevron, race_names, race_kicks);
        for (int i = 0; good && i < kNameSpots; ++i)
            good = std::find(std::begin(race_names), std::end(race_names), g_names[i]) == std::end(race_names);
        for (int i = 0; good && i < kKickSpots; ++i)
            good = (*g_kicks[i] == kKickGame || *g_kicks[i] == kKickNone) && g_kicks[i] != race_kicks[0] && g_kicks[i] != race_kicks[1];
        if (!good) {
            log("arrows: the chevron's colour data is not as expected: they stay the game's pink");
            g_names[0] = nullptr;
        } else {
            for (int i = 0; i < kNameSpots; ++i)
                g_names_was[i] = *g_names[i];
        }
    }
    g_colour = to;
    if (!g_names[0])
        return;
    for (int i = 0; i < kNameSpots; ++i)
        *g_names[i] = to < 0 ? g_names_was[i] : kArrowColours[to][kNamePlaces[i]];
    for (std::uint32_t* kick : g_kicks)
        *kick = to < 0 ? kKickGame : kKickNone;
}

// What the game's colour table holds for each colour now, for the line and the menu, which draw with
// plain colours: so they look as the arrows do. Every five seconds, on the tick.
constexpr std::uint32_t kColourOfRva = 0x47E790, // void (table, u8 rgba[4], name); it takes the table's lock itself
                        kColourTableRva = 0x9E24DB8;
constexpr std::uint8_t kColourOfCode[16] = {0x48, 0x89, 0xD0, 0xC7, 0x02, 0xFF, 0xFF, 0xFF, 0xFF, 0x44, 0x89, 0xC2, 0x49, 0x89, 0xC0, 0xE9};
std::atomic<COLORREF> g_looks[kArrowColourCount];
const bool g_looks_begun = [] {
    std::copy(std::begin(kColourLooks), std::end(kColourLooks), g_looks);
    return true;
}();
void read_looks(std::uint64_t now)
{
    static std::uint64_t next = 0;
    void* table = *reinterpret_cast<void**>(g_base + kColourTableRva);
    if (now < next || !table)
        return;
    next = now + 5000;
    if (std::memcmp(reinterpret_cast<const void*>(g_base + kColourOfRva), kColourOfCode, sizeof kColourOfCode)) {
        next = ~0ULL;
        log("arrows: the game's colour table is not as expected: the line's colours are near the arrows', not the same");
        return;
    }
    for (int i = 0; i < kArrowColourCount; ++i) {
        std::uint32_t is = 0;
        reinterpret_cast<void (*)(void*, std::uint32_t*, std::uint32_t)>(g_base + kColourOfRva)(table, &is, kArrowColours[i][0]);
        g_looks[i] = is & 0xFFFFFF;
    }
}

// --- the line ---

#include "line.inc"

// The whole of the followed route, for the line: the game's memory, so the caller is under a guard.
bool read_route(std::vector<Point>& out)
{
    const std::uint8_t* slot = route_slot(g_follow);
    const std::int32_t count = slot ? *reinterpret_cast<const std::int32_t*>(slot + kGpsCount) : 0;
    if (count < 2 || count > kGpsMost)
        return false;
    const float* points = reinterpret_cast<const float*>(slot + kGpsPoints);
    out.resize(static_cast<std::size_t>(count));
    for (std::size_t i = 0; i < out.size(); ++i)
        out[i] = {points[i * 4], points[i * 4 + 1], points[i * 4 + 2]};
    // Being replaced just now: looked at again next time.
    return *reinterpret_cast<const std::int32_t*>(slot + kGpsCount) == count && points[0] == out[0].x && points[1] == out[0].y;
}

void drop_line()
{
    g_road.list.clear();
    g_road.pace = 0.0f;
    g_line_live = false;
}

void place_line(Point car, float speed, std::uint64_t now)
{
    if (!g_road.list.empty() && now - g_road.at < 190)
        return;
    std::vector<Point> route;
    if (!read_route(route))
        return; // the line stays
    if (place_road(route, car, speed, now) && !g_road.list.empty())
        g_line_live = true;
    else
        drop_line();
}

// What the tick hands over for the frames until the next one: they run on other threads, and far more often.
struct LineView {
    std::vector<RoadPoint> list;
    float left = 0.0f, speed = 0.0f, pace = 0.0f, offset = 0.0f, strength = 0.0f;
    std::uint32_t rgb = 0;
    int most = 0;
    std::uint64_t at = 0, handed = 0;
} g_view;
SRWLOCK g_view_lock = SRWLOCK_INIT;
std::atomic<int> g_strips_asked{0};

// Each tick: the ground under the points that have none yet, nearest first, and the line as it is now.
void line_step()
{
    const std::uint64_t now = GetTickCount64();
    const float reach = line_reach(g_road.pace);
    int asks = 0;
    for (std::size_t i = g_road.list.size(); g_strength && i-- > 0 && asks < 12 && !g_arrows_dead;) { // it may not be loaded yet
        RoadPoint& a = g_road.list[i];
        if (a.ground || g_road.left - a.from < -30.0f || g_road.left - a.from > reach + 25.0f || (a.asked && now - a.asked <= 400))
            continue;
        ++asks;
        a.asked = now;
        float z = 0.0f, along = 0.0f, across = 0.0f;
        if (!ground_under({a.x, a.y, a.road}, a.line[0], a.line[1], z, along, across) || std::hypot(along, across) > 0.8f)
            continue;
        a.ground = true;
        a.z = z;
        a.up[0] = -a.line[0] * along - a.line[1] * across, a.up[1] = a.line[0] * across - a.line[1] * along, a.up[2] = 1.0f;
    }
    const bool mission = g_follow == kMissionSlot;
    LineView view{g_road.list, g_road.left, g_road.speed, g_road.pace, road_offset(), static_cast<float>(g_strength * g_set.opacity) / (kFull * 100),
                  g_looks[mission ? g_set.mission_colour : g_set.colour], mission ? kStripMission : kStripMost, g_road.at, now};
    if (!g_strength || g_arrows_dead)
        view.list.clear();
    AcquireSRWLockExclusive(&g_view_lock);
    std::swap(g_view, view);
    ReleaseSRWLockExclusive(&g_view_lock);

    static std::uint64_t said = 0;
    if (g_line_live && now - said > 60000) {
        if (said)
            log("line: %d strips asked for, %d markers in the game's last frame", g_strips_asked.load(), *reinterpret_cast<const std::uint16_t*>(g_base + kShownMarkersRva));
        said = now;
    }
}

// Every frame the game draws, on whichever thread closes its list of markers, just before it does.
void line_frame()
{
    RoadMarker markers[kStripMost];
    int count = 0;
    const std::uint64_t now = GetTickCount64();
    AcquireSRWLockExclusive(&g_view_lock);
    if (const LineView& v = g_view; v.list.size() > 1 && now - v.handed < 1000) {
        const float gone = static_cast<float>((std::min)(now - v.at, std::uint64_t{500})) / 1000.0f, left = v.left - v.speed * gone;
        StripMaker strips{v.list, left, v.offset, v.most, {}};
        strips.run();
        for (int i = 0; i < strips.n; ++i)
            count += pose_strip(strips.out[i], left, line_reach(v.pace), v.rgb, v.strength, markers[count]);
    }
    ReleaseSRWLockExclusive(&g_view_lock);
    for (int i = 0; i < count; ++i)
        reinterpret_cast<void (*)(const RoadMarker*)>(g_base + kShowMarkerRva)(&markers[i]);
    g_strips_asked = count;
}
void (*g_close_markers)() = nullptr;
void close_markers_hook()
{
    static std::atomic<bool> dead{false};
    while (!g_close_markers) // called between the patch and the store of what it returned
        _mm_pause();
    if (g_line_live && !dead) {
        __try {
            line_frame();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            dead = true;
            log("line: a fault in the game's markers: no line until the game restarts");
        }
    }
    g_close_markers();
}

// --- the turn signals ---

// Has the vehicle signal `side`. Asked again twice a second, in case the game took the light back:
// setting an indicator that is on already does nothing (read in the title's code, RVA 0x6C4F0).
void signal(int side, std::uint64_t now)
{
    if (g_signals_dead || (side == g_signalled && (!side || now - g_signalled_at < 500)))
        return;
    auto indicator = [](const std::uint64_t* vehicle, int which, bool on) {
        Call c;
        c.push_u64(vehicle[0]); // an entity handle is two cells
        c.push_u64(vehicle[1]);
        c.push_u64(which > 0);
        c.push_u64(on);
        Frame frame{c.args, c.returns, c.count, 0};
        if (guarded(g_base + n_indicator, &frame))
            return;
        g_signals_dead = true;
        log("signals: the indicators' native faulted: no turn signals until the game restarts");
    };
    if (g_signalled && side != g_signalled)
        indicator(g_signalled_on, g_signalled, false);
    if (side && !g_signals_dead) {
        g_signalled_on[0] = g_vehicle[0], g_signalled_on[1] = g_vehicle[1];
        indicator(g_signalled_on, side, true);
    }
    if (side != g_signalled)
        log("signals: %s", side > 0 ? "left" : side < 0 ? "right" : "off");
    g_signalled = side;
    g_signalled_at = now;
}

// --- each tick ---

// Twice a second (ini_int reads the file only when it was written). True when what lies on the route
// has to be laid afresh.
bool arrow_settings(std::uint64_t now)
{
    if (g_set_read && now - g_set_read < 500)
        return false;
    g_set_read = now ? now : 1;
    auto number = [](const wchar_t* name, int otherwise, int least, int most) {
        const int value = ini_int(name, otherwise);
        return value < least || value > most ? otherwise : value;
    };
    ArrowSet now_set;
    now_set.on = option(L"arrows", true);
    now_set.line = ini_int(L"arrows_look", 0) == 1 && g_line_works;
    now_set.signs = option(L"turn_signs", true);
    now_set.signals = option(L"turn_signals", true);
    now_set.pulse = option(L"arrows_pulse", true);
    now_set.mission = option(L"arrows_mission", true);
    now_set.mission_colour = number(L"arrows_mission_colour", 9, 0, kArrowColourCount - 1);
    now_set.colour = number(L"arrows_colour", 7, 0, kArrowColourCount - 1);
    now_set.spacing = number(L"arrows_spacing", 5, 3, 10);
    now_set.reach = number(L"arrows_distance", 200, 50, 600);
    now_set.volume = number(L"voice_volume", 20, 0, 100);
    now_set.voice = number(L"voice", 1, 0, kVoices);
    now_set.chime = option(L"voice_chime", true);
    now_set.opacity = number(L"arrows_opacity", 100, 10, 100);
    now_set.size = number(L"arrows_size", 100, 50, 200);
    now_set.show = number(L"arrows_show", kShowAll, kShowAll, kShowTurns);
    now_set.far_fade = option(L"arrows_far_fade", false);
    if (now_set.reach > (kArrowMost - 3) * now_set.spacing)
        now_set.reach = (kArrowMost - 3) * now_set.spacing; // as far as the game's icons go
    const bool changed = now_set.spacing != g_set.spacing || now_set.reach != g_set.reach || now_set.on != g_set.on
        || now_set.line != g_set.line || now_set.signs != g_set.signs
        || now_set.size != g_set.size || now_set.show != g_set.show;
    g_set = now_set;
    return changed;
}

// Which slot to follow, `own` and `mission` saying whether each holds a route now. The player's own
// waypoint comes first and takes over at once.
int followed(bool own, bool mission, std::uint64_t now)
{
    if (own)
        g_own_held = now;
    if (mission)
        g_mission_held = now;
    if (own || !g_set.mission)
        return kWaypointSlot;
    if (g_follow == kMissionSlot)
        return kMissionSlot;
    return mission && (!g_own_held || now - g_own_held >= kOwnHeldMs) ? kMissionSlot : kWaypointSlot;
}

// A sign over each turn within reach.
void layout_signs(float here)
{
    for (Arrow& a : g_signs) {
        if (a.slot < 0)
            continue;
        float off = 0.0f;
        a.ahead = along_line(a.anchor, here + a.ahead - 30.0f, here + a.ahead + 10.0f, off) - here;
        const bool turns = std::any_of(g_turns, g_turns + g_turn_n, [&](const Turn& e) { return same_turn(e, a.side, a.anchor); });
        if (off > kOffLine || a.ahead < kGone || (!turns && a.ahead > kSignKept))
            take(a);
    }
    for (int i = 0; i < g_turn_n && !g_arrows_dead; ++i) {
        const Turn& t = g_turns[i];
        if (t.s - here < kFirst || t.s - here > kSignReach
            || std::any_of(std::begin(g_signs), std::end(g_signs), [&](const Arrow& a) { return a.slot >= 0 && same_turn(t, a.side, a.anchor); }))
            continue;
        Arrow* a = std::find_if(std::begin(g_signs), std::end(g_signs), [](const Arrow& e) { return e.slot < 0; });
        if (a == std::end(g_signs))
            break;
        a->ahead = t.s - here;
        if (lay_sign(*a, t))
            log("sign: %s%s, %.0f degrees, %.0f m ahead", t.keep ? "keep " : "", t.side > 0 ? "left" : "right", t.angle, a->ahead);
    }
}

// Which arrows are still on the route ahead, and where new ones are wanted. The signs and the signal too.
void layout(Point car, float speed)
{
    const float spacing = static_cast<float>(g_set.spacing), reach = static_cast<float>(g_set.reach);
    g_turn_reach = g_set.voice ? kTalkReach : kTurnReach;
    float read = (std::max)(reach, g_set.voice ? kTalkReach - 80.0f : kSignReach);
    if (g_set.on && !g_set.line && g_set.show != kShowAll) { // the turns decide where the furthest arrows lie
        read = (std::max)(read, reach + kNearBefore);
        g_turn_reach = (std::max)(g_turn_reach, reach + kNearBefore + 100.0f);
    }
    if (!read_line(read + 120.0f))
        return; // no route to read just now: the arrows stay
    float off = 0.0f, base = -1.0f, nearest = 1e9f;
    const float here = along_line(car, 0.0f, 80.0f, off);
    choose_signal(g_signal, car, here, off, speed);
    if (g_follow == kMissionSlot && off > kMissionNear) {
        clear_arrows();
        return;
    }
    if (g_set.voice)
        say(choose_words(g_talk, {car, here, off, speed, g_follow == kWaypointSlot ? g_job.waypoint : 0, g_line_whole, voice_busy(), GetTickCount64()}), speed);
    if (g_set.signs)
        layout_signs(here);
    if (g_set.on && g_set.line)
        place_line(car, speed, GetTickCount64());
    if (!g_set.on || g_set.line)
        return;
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
    float held[kArrowMost * 2];
    int held_n = 0;
    for (const Arrow& a : g_arrows)
        if (a.slot >= 0)
            held[held_n++] = here + a.ahead;
    g_want_n = g_want_next = 0;
    for (; s <= last && g_want_n < kArrowMost; s += spacing) {
        if (!wanted_at(s, spacing, held, held_n))
            continue;
        const Point before = line_point(s - kSmooth), on = line_point(s), after = line_point(s + kSmooth);
        const float dx = after.x - before.x, dy = after.y - before.y, length = std::hypot(dx, dy);
        if (length < 0.01f)
            continue;
        held[held_n++] = s;
        g_wants[g_want_n++] = {on,
                               {(before.x + 2.0f * on.x + after.x) / 4.0f, (before.y + 2.0f * on.y + after.y) / 4.0f,
                                (before.z + 2.0f * on.z + after.z) / 4.0f},
                               dx / length, dy / length, s - here};
    }
    // An arrow laid where the road had not loaded yet is laid again once it has: two looked at, four times a second.
    if (const std::uint64_t now = GetTickCount64(); now - g_reground_at >= 250) {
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

// 15 times a second: whether arrows are to show, and the layout when the car moved.
void look(std::uint64_t now)
{
    Call me;
    if (!me.run(n_player_ped) || !(me.returns[0] | me.returns[1])) {
        g_target = g_signal.side = 0;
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
        g_driving = in.run(n_in_vehicle) && (in.returns[0] & 0xFF) && g_wheel != Wheel::Other; // no arrows for a passenger
        const bool own = slot_flag(n_has, kWaypointSlot), own_pending = slot_flag(n_pending, kWaypointSlot);
        bool mission = g_set.mission && slot_flag(n_has, kMissionSlot);
        if (mission) { // a race has chevrons of its own
            const std::uint8_t* slot = route_slot(kMissionSlot);
            mission = slot && slot[kGpsKind] != kGpsThroughPoints;
        }
        if (const int slot = followed(own || own_pending, mission, now); slot != g_follow) {
            clear_arrows(); // they lie along the other route, in its colour
            g_strength = 0;
            g_layout_at = 0;
            g_follow = slot;
            log("arrows: along %s route", slot == kMissionSlot ? "the mission's" : "the waypoint's");
        }
        if (g_follow == kMissionSlot) {
            g_route = mission || now - g_mission_held < kMissionHeldMs;
            g_pending = slot_flag(n_pending, kMissionSlot);
        } else {
            g_route = own;
            g_pending = own_pending;
        }
    }
    if (g_set.voice && g_driving && !g_route && g_follow == kWaypointSlot && g_talk.route && !g_talk.arrived && now - g_own_held > 500 && !waypoint_active())
        say(route_gone(g_talk, now, voice_busy()), 0.0f);
    if (!g_driving || !g_route) {
        g_target = g_signal.side = 0;
        return;
    }
    Call where;
    where.push_u64(me.returns[0]);
    where.push_u64(me.returns[1]);
    where.push_u64(0);
    if (!arrow_native(n_coords, where))
        return;
    const Point car{std::bit_cast<float>(static_cast<std::uint32_t>(where.returns[0])),
                    std::bit_cast<float>(static_cast<std::uint32_t>(where.returns[0] >> 32)),
                    std::bit_cast<float>(static_cast<std::uint32_t>(where.returns[1]))};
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
    float speed = 0.0f;
    if (g_set.signals || g_set.voice || g_set.line) {
        Call fast;
        fast.push_u64(me.returns[0]);
        fast.push_u64(me.returns[1]);
        if (!arrow_native(n_speed, fast))
            return;
        speed = std::bit_cast<float>(static_cast<std::uint32_t>(fast.returns[0]));
    }
    layout(car, speed);
}

void arrows_step()
{
    const std::uint64_t now = GetTickCount64();
    const bool changed = arrow_settings(now);
    if (!g_set.on && !g_set.signs && !g_set.signals && !g_set.voice) {
        g_signal.side = 0;
        signal(0, now);
        if (g_arrows_live) {
            clear_arrows();
            colour(-1);
            g_arrows_live = false;
            log("arrows: off");
        }
        return;
    }
    if (!g_arrows_live) {
        for (const IconSig& sig : kIconSigs)
            if (std::memcmp(reinterpret_cast<void*>(g_base + sig.rva), sig.bytes, sizeof sig.bytes)) {
                g_arrows_dead = true;
                log("arrows: the game's icon code is not the one this was written for: no arrows");
                return;
            }
        g_arrows_live = true;
        log("arrows: %s%s, %d m apart as far as %d m; over turns: %s; turn signals: %s; voice: %d", g_set.on ? "on" : "off", g_set.line ? " as a line" : "", g_set.spacing,
            g_set.reach, g_set.signs ? "on" : "off", g_set.signals ? "on" : "off", g_set.voice);
    }
    read_looks(now);
    if (changed)
        clear_arrows(); // laid afresh with the new spacing and reach
    if (now - g_looked >= 66) {
        g_looked = now;
        look(now);
    }
    signal(g_set.signals && (g_vehicle[0] | g_vehicle[1]) ? g_signal.side : 0, now);
    if (const int want = g_follow == kMissionSlot ? g_set.mission_colour : g_set.colour; g_colour != want)
        colour(want); // after look, which chooses the route, and before any arrow is laid along it
    if (g_target)
        for (int laid = 0; laid < kLayPerTick && g_want_next < g_want_n && !g_arrows_dead; ++g_want_next, ++laid) {
            Arrow* a = std::find_if(std::begin(g_arrows), std::end(g_arrows), [](const Arrow& r) { return r.slot < 0; });
            const Want& w = g_wants[g_want_next];
            if (a == std::end(g_arrows))
                break;
            a->anchor = w.anchor, a->pos = w.pos, a->dx = w.dx, a->dy = w.dy, a->ahead = w.ahead;
            a->phase = static_cast<std::uint8_t>(g_serial++ % 10);
            if (!lay(*a)) { // the game has none to spare: asked again at the next layout
                g_want_n = 0;
                break;
            }
        }
    // The race's wave: each arrow pulses once a second, a tenth of a second after the one before it.
    if (const std::uint64_t step = now / 100; step != g_pulse_step) {
        g_pulse_step = step;
        const std::uint32_t state = kStatePulse;
        const IconStates list{1, 1, &state, 0};
        for (const Arrow& a : g_arrows)
            if (g_set.pulse && a.slot >= 0 && a.shown && a.phase == step % 10 && ours(a)) {
                reinterpret_cast<void (*)(int, const IconStates*)>(g_base + kIconStateRva)(a.slot, &list);
                reinterpret_cast<void (*)(int, float, int)>(g_base + kIconNumberRva)(a.slot, arrow_size(), 0);
            }
    }
    // Strength: all of them fade together when they go or come, and each fades as the car reaches it.
    if (g_strength != g_target)
        g_strength += g_target > g_strength ? 1 : -1;
    auto fade = [](Arrow& a, bool on_road) {
        if (a.slot < 0)
            return;
        const float share = (a.ahead - kGone) / kFadeOver;
        const int near_step = share >= 1.0f ? kFull : share <= 0.0f ? 0 : static_cast<int>(std::ceil(share * kFull));
        const int want = strength_at(a.ahead, near_step, on_road);
        if (want == a.shown)
            return;
        if (ours(a))
            reinterpret_cast<void (*)(int, float)>(g_base + kIconFadeRva)(a.slot, static_cast<float>(want) / 100.0f);
        a.shown = static_cast<std::uint8_t>(want);
    };
    for (Arrow& a : g_arrows)
        fade(a, true);
    for (Arrow& a : g_signs)
        fade(a, false);
    if (g_line_live || !g_view.list.empty())
        line_step();
    if (!g_strength && !g_target && (g_arrows_out || g_line_live))
        clear_arrows();
}

// The arrows read the game's memory and call its icon code: a fault in either ends them, with the
// arrows already out left where they are.
void arrows_tick()
{
    if (g_arrows_dead) {
        signal(0, GetTickCount64()); // not left blinking
        return;
    }
    __try {
        arrows_step();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_arrows_dead = true;
        log("arrows: a fault in the game's icons or route: no arrows until the game restarts");
    }
}
