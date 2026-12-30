// x3GPS's spoken directions: what to say, and when. Not a header: arrows.inc includes this, after the
// route's line and its turns, which are all it goes by. Saying it is voice.cpp's.
//
// A turn is called once, early enough for the car's speed ("In two hundred yards, turn left"), a turn
// that follows it closely in the same breath, and a chime marks the corner itself. When the words would
// not be out in time to act on them, shorter ones are said, or the chime alone. Nothing is queued: while
// something is being said the rest waits, and what is said after it is right for where the car is then.

constexpr float kYards = 91.44f;        // a hundred of them, in metres
constexpr float kTalkReach = 480.0f;    // turns are looked for this far along the line: 400 yards, and what lies behind the car
constexpr float kCallAhead = 8.0f;      // seconds before a turn it is called: never nearer than 200 yards, nor from beyond 400
constexpr float kTimeToAct = 2.0f;      // seconds that must be left before the turn when the words are out
constexpr std::uint64_t kBreathMs = 1500; // between one call and the next
constexpr float kPlainWithin = 60.0f;   // metres: nearer than this a turn is called without a distance
constexpr float kTooLate = 8.0f;        // nearer than this it is not called at all
constexpr float kThenWithin = 70.0f;    // a turn this close after another is told with it, or at speed
constexpr float kThenSeconds = 4.0f, kThenMost = 200.0f; // one this many seconds after it, up to so many metres
constexpr float kSayDelay = 0.8f;       // seconds until the distance has been heard
constexpr float kArriveWithin = 35.0f, kArriveLost = 80.0f; // metres of route left: arrived; arrived if the route goes
constexpr std::uint64_t kWrongMs = 3000, kWrongAgainMs = 25000;

struct Told { // a turn that has been called
    int side = 0; // 0: the record is free
    Point at;
    float least = 0.0f;  // the nearest it has been, metres ahead
    bool chimed = false;
    std::uint64_t since = 0, seen = 0;
};
struct Talk {
    Told told[6];
    std::int32_t route = 0;  // the waypoint whose route has been announced
    bool arrived = false;
    float left = 1e9f;       // metres of route left when last seen
    std::uint64_t left_at = 0;
    bool talking = false;    // the last thing said was words, not the chime
    std::uint64_t busy_at = 0; // when it was last heard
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

// How long the words take, in seconds.
float seconds_of(Words words)
{
    return static_cast<float>(voice_clip(g_set.voice, words.clip, nullptr) + voice_clip(g_set.voice, words.then, nullptr)) / 24000.0f;
}

// Whether `t` is the turn of `e`. A turn's place shifts as more of its bend comes into reach and when the
// route is planned anew, so until it has been reached a turn the same way nearby is taken for it.
bool is_told(const Told& e, const Turn& t)
{
    return e.side && (same_turn(t, e.side, e.at) || (!e.chimed && t.side == e.side && flat(t.at, e.at) < 40.0f));
}

Told* told_of(Talk& talk, const Turn& t)
{
    Told* best = nullptr;
    for (Told& e : talk.told)
        if (is_told(e, t) && (!best || flat(e.at, t.at) < flat(best->at, t.at)))
            best = &e;
    return best;
}

Told& tell(Talk& talk, const Turn& t, float ahead, std::uint64_t now)
{
    // A free record, else the oldest.
    Told* e = std::min_element(std::begin(talk.told), std::end(talk.told),
                             [](const Told& a, const Told& b) { return (a.side ? a.seen + 1 : 0) < (b.side ? b.seen + 1 : 0); });
    *e = {t.side, t.at, ahead, false, now, now};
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
        talk.route = d.route; // the turns called stay called: the new route may well begin as the old one did
        talk.arrived = false;
        if (left > 100.0f) {
            talk.talking = true;
            return {kClipStart};
        }
    }
    talk.left = left;
    talk.left_at = d.now;
    if (d.busy)
        talk.busy_at = d.now;
    if (left > 200.0f)
        talk.arrived = false;

    for (Told& e : talk.told) { // forget the turns that are behind, and those come to a second time
        if (!e.side)
            continue;
        const Turn* t = std::find_if(g_turns, g_turns + g_turn_n, [&](const Turn& o) { return o.s >= d.here && is_told(e, o); });
        if (t < g_turns + g_turn_n) {
            e.seen = d.now;
            e.at = t->at;
            e.least = (std::min)(e.least, t->s - d.here);
            if (t->s - d.here > e.least + 60.0f && d.now - e.since > 15000)
                e.side = 0;
        } else if (d.now - e.seen > 10000) {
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
        talk.talking = true;
        return {kClipWrongWay};
    }
    if (d.off > kOffRoute || talk.wrong_since || talk.arrived)
        return {};

    const Turn* next = std::find_if(g_turns, g_turns + g_turn_n, [&](const Turn& t) { return t.s > d.here; });
    if (next == g_turns + g_turn_n)
        return {};
    const float ahead = next->s - d.here;
    if (Told* e = told_of(talk, *next)) { // called already, once and for all: only the corner is left to mark
        if (e->chimed || ahead > std::clamp(d.speed * 1.5f, 12.0f, 80.0f))
            return {};
        e->chimed = true;
        talk.talking = false;
        return {kClipChime};
    }
    if (ahead > std::clamp(d.speed * kCallAhead, 2.0f * kYards, 4.0f * kYards + d.speed * kSayDelay)
        || (talk.talking && d.now - talk.busy_at < kBreathMs))
        return {};
    if (ahead < kTooLate) { // it is here: not even the chime
        tell(talk, *next, ahead, d.now).chimed = true;
        return {};
    }
    // The fullest words that end while there is still time to act on them. When none do, the turn gets its chime only.
    const float heard = ahead - d.speed * kSayDelay; // how far it is when the distance has been heard
    const int hundreds = heard < kPlainWithin ? 0 : std::clamp(static_cast<int>(std::lround(heard / kYards)), 1, 4), act = act_of(*next);
    const Turn* after = next + 1;
    const bool two = act != kActUTurn && after < g_turns + g_turn_n && after->s - next->s <= std::clamp(d.speed * kThenSeconds, kThenWithin, kThenMost);
    tell(talk, *next, ahead, d.now);
    for (const int far_off : {hundreds, 0})
        for (const bool both : {true, false}) {
            if (both && !two)
                continue;
            const Words words = both ? Words{clip_lead(far_off, act), clip_then(act_of(*after))} : Words{clip_call(far_off, act)};
            if (ahead - d.speed * seconds_of(words) < (std::max)(d.speed * kTimeToAct, kTooLate))
                continue;
            if (both)
                tell(talk, *after, after->s - d.here, d.now);
            talk.talking = true;
            return words;
        }
    return {};
}

// The route has gone. The game takes the waypoint away on arrival, maybe before the end was in reach.
Words route_gone(Talk& talk, std::uint64_t now, bool busy)
{
    if (busy || !talk.route || talk.arrived || talk.left > kArriveLost || now - talk.left_at > 3000)
        return {};
    talk.arrived = true;
    return {kClipArrived};
}
