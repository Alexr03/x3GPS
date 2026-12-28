// x3GPS's spoken directions: what to say, and when. Not a header: arrows.inc includes this, after the
// route's line and its turns, which are all it goes by. Saying it is voice.cpp's.
//
// A turn is called once from far enough off ("In two hundred yards, turn left"), a turn that follows
// it closely in the same breath, and a chime marks the corner itself. Nothing is queued: while
// something is being said the rest waits, and what is said after it is right for where the car is then.

constexpr float kYards = 91.44f;        // a hundred of them, in metres
constexpr float kTalkReach = 480.0f;    // turns are looked for this far along the line: 400 yards, and what lies behind the car
constexpr float kFastFrom = 25.0f;      // m/s from which a turn is called from 400 yards, not 200
constexpr float kPlainWithin = 60.0f;   // metres: nearer than this a turn is called without a distance
constexpr float kTooLate = 8.0f;        // nearer than this it is not called at all
constexpr float kThenWithin = 70.0f;    // a turn this close after another is told with it
constexpr float kSayDelay = 0.8f;       // seconds until the distance has been heard
constexpr float kArriveWithin = 35.0f, kArriveLost = 80.0f; // metres of route left: arrived; arrived if the route goes
constexpr std::uint64_t kWrongMs = 3000, kWrongAgainMs = 25000;

struct Told { // a turn that has been called
    int side = 0; // 0: the record is free
    Point at;
    float least = 0.0f;  // the nearest it has been, metres ahead
    int hundreds = 0;    // the distance it was called with
    bool chimed = false;
    std::uint64_t seen = 0;
};
struct Talk {
    Told told[6];
    std::int32_t route = 0;  // the waypoint whose route has been announced
    bool arrived = false;
    float left = 1e9f;       // metres of route left when last seen
    std::uint64_t left_at = 0;
    Point was;               // where the car was a few metres ago
    bool moved = false;
    std::uint64_t wrong_since = 0, wrong_said = 0;
};
struct Words {
    int clip = -1, then = -1; // clip -1: nothing to say
};
// What the talk goes by, besides the line and the turns.
struct Drive {
    Point car;
    float here = 0.0f, off = 0.0f, speed = 0.0f; // metres along the line and from it; m/s
    std::int32_t route = 0;   // the player's own waypoint; 0 on a mission's route
    bool whole = false;       // the line reaches the route's end
    bool busy = false;        // something is being said
    std::uint64_t now = 0;
};

int act_of(const Turn& t)
{
    if (t.angle > 150.0f)
        return kActUTurn;
    return t.side > 0 ? (t.keep ? kActKeepLeft : kActLeft) : (t.keep ? kActKeepRight : kActRight);
}

Told* told_of(Talk& talk, const Turn& t)
{
    for (Told& e : talk.told)
        if (e.side && same_turn(t, e.side, e.at))
            return &e;
    return nullptr;
}

Told& tell(Talk& talk, const Turn& t, float ahead, int hundreds, std::uint64_t now)
{
    Told* e = told_of(talk, t);
    if (!e) // a free record, else the oldest
        e = std::min_element(std::begin(talk.told), std::end(talk.told),
                             [](const Told& a, const Told& b) { return (a.side ? a.seen + 1 : 0) < (b.side ? b.seen + 1 : 0); });
    *e = {t.side, t.at, ahead, hundreds, false, now};
    return *e;
}

// Whether the car has been driving against the route for a while.
bool wrong_way(Talk& talk, const Drive& d)
{
    const float moved = flat(d.car, talk.was);
    if (!talk.moved || moved > 40.0f) { // the first look, or put somewhere else
        talk.was = d.car;
        talk.moved = true;
        talk.wrong_since = 0;
        return false;
    }
    if (moved >= 3.0f) {
        const Point on = line_point(d.here), next = line_point(d.here + 10.0f);
        const float length = flat(on, next);
        const float along = length > 1.0f ? ((d.car.x - talk.was.x) * (next.x - on.x) + (d.car.y - talk.was.y) * (next.y - on.y)) / (length * moved) : 1.0f;
        if (along > -0.6f || d.speed < 5.0f || d.off > 60.0f)
            talk.wrong_since = 0;
        else if (!talk.wrong_since)
            talk.wrong_since = d.now;
        talk.was = d.car;
    } else if (d.speed < 1.0f) {
        talk.wrong_since = 0;
    }
    return talk.wrong_since && d.now - talk.wrong_since >= kWrongMs;
}

// What to say now, remembering it as said.
Words choose_words(Talk& talk, const Drive& d)
{
    const float left = d.whole ? g_line_at[g_line_n - 1] - d.here : 1e9f;
    if (d.route && d.route != talk.route) { // a new waypoint
        if (d.busy)
            return {};
        talk = {};
        talk.route = d.route;
        if (left > 100.0f)
            return {kClipStart};
    }
    talk.left = left;
    talk.left_at = d.now;
    if (left > 200.0f)
        talk.arrived = false;

    for (Told& e : talk.told) { // forget the turns that are behind, and those come to a second time
        if (!e.side)
            continue;
        const Turn* t = std::find_if(g_turns, g_turns + g_turn_n, [&](const Turn& o) { return o.s >= d.here && same_turn(o, e.side, e.at); });
        if (t < g_turns + g_turn_n) {
            e.seen = d.now;
            e.at = t->at;
            e.least = (std::min)(e.least, t->s - d.here);
            if (t->s - d.here > e.least + 60.0f)
                e.side = 0;
        } else if (d.now - e.seen > 4000) {
            e.side = 0;
        }
    }
    const bool wrong = wrong_way(talk, d);
    if (d.busy)
        return {}; // the chime too: the turn is being talked about
    if (d.route && !talk.arrived && left < kArriveWithin) {
        talk.arrived = true;
        return {kClipArrived};
    }
    if (wrong) {
        if (talk.wrong_said && d.now - talk.wrong_said < kWrongAgainMs)
            return {};
        talk.wrong_said = d.now;
        return {kClipWrongWay};
    }
    if (d.off > kOffRoute || talk.wrong_since || talk.arrived)
        return {};

    const Turn* next = std::find_if(g_turns, g_turns + g_turn_n, [&](const Turn& t) { return t.s > d.here; });
    if (next == g_turns + g_turn_n)
        return {};
    const float ahead = next->s - d.here, heard = ahead - d.speed * kSayDelay; // how far it is when the words are out
    Told* e = told_of(talk, *next);
    if (e && !e->chimed && ahead <= std::clamp(d.speed * 1.5f, 12.0f, 45.0f)) {
        e->chimed = true;
        return {kClipChime};
    }
    // Called from 200 yards, from 400 at speed; what was called from 300 or more is called once more.
    const float again = (std::max)(kYards, d.speed * 4.5f);
    const bool due = !e ? heard <= kYards * (d.speed >= kFastFrom ? 4.0f : 2.0f) : e->hundreds >= 3 && heard <= again && ahead > kPlainWithin;
    if (!due)
        return {};
    if (ahead < kTooLate) { // no time for words: neither they nor the chime
        tell(talk, *next, ahead, 0, d.now).chimed = true;
        return {};
    }
    const int hundreds = heard < kPlainWithin ? 0 : std::clamp(static_cast<int>(std::lround(heard / kYards)), 1, 4), act = act_of(*next);
    tell(talk, *next, ahead, hundreds, d.now);
    const Turn* after = next + 1;
    if (act != kActUTurn && after < g_turns + g_turn_n && after->s - next->s <= kThenWithin) {
        tell(talk, *after, after->s - d.here, 0, d.now);
        return {clip_lead(hundreds, act), clip_then(act_of(*after))};
    }
    return {clip_call(hundreds, act)};
}

// The route has gone. The game takes the waypoint away on arrival, maybe before the end was in reach.
Words route_gone(Talk& talk, std::uint64_t now, bool busy)
{
    if (busy || !talk.route || talk.arrived || talk.left > kArriveLost || now - talk.left_at > 3000)
        return {};
    talk.arrived = true;
    return {kClipArrived};
}
