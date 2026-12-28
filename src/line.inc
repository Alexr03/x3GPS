// The other look of the route on the road: one solid line. Not a header: arrows.inc includes this.
//
// From GPS-Tools by Broekmans (MIT, see vendor/gps-tools), where it was worked out: the game's own marker
// arrow, laid on its side and stretched, is a strip with straight ends and a small bend in its middle, so
// strips of any length join into a line and the bend goes with the curve. The game forgets
// its markers after each frame, so the strips are asked for in every one, where it closes its list of them.
// (That place, and the list's room for 128, were read in the title's code and measured in the running game.)

constexpr std::uint32_t kShowMarkerRva = 0x39FF910; // void (const RoadMarker*)
constexpr std::uint8_t kShowMarkerCode[28] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0xE8, 0xF2, 0x14, 0x82, 0x01,
                                              0x84, 0xC0, 0x0F, 0x84, 0x85, 1,    0,    0,    0xE8, 0xA5, 0x69, 0x58, 0x01, 0x84};
struct alignas(16) RoadMarker {
    float at[4], facing[4], turn[4], size[4], none[4]; // turn: about x, y and z in radians, done y first, then x, then z
    std::uint32_t kind, colour;                        // 0xAABBGGRR
    std::uint64_t zero, no_picture;
    std::uint32_t flags, zero2;
};
static_assert(sizeof(RoadMarker) == 0x70 && offsetof(RoadMarker, kind) == 0x50 && offsetof(RoadMarker, no_picture) == 0x60);
constexpr std::uint32_t kCloseMarkersRva = 0xB16980, // void (): once a frame, before the markers are placed and drawn
                        kShownMarkersRva = 0x9162C10; // u16: how many the last frame had
constexpr std::size_t kCloseMarkersStolen = 5; // push r14; push rsi; push rdi; push rbx
constexpr std::uint8_t kCloseMarkersCode[kCloseMarkersStolen] = {0x41, 0x56, 0x56, 0x57, 0x53};
constexpr std::uint32_t kMarkerArrow = 0x0C5B4035; // joaat("MARKERTYPE_ARROW")
constexpr std::uint64_t kNoPicture = 0xFFFFFFFF003FFFFFULL;

constexpr float kStep = 3.0f;        // metres between the line's points
constexpr float kLineReach = 125.0f, kLineReachMost = 160.0f; // at a standstill, and at most: further with speed
constexpr float kLineBehind = 27.0f; // it goes on this far behind the car, so it does not begin in view
constexpr float kLineRound = 6.0f;   // corners are rounded over this much of the route either way
constexpr float kLineThick = 0.05f, kStripWide = 0.3f, kStripScale = kStripWide / 0.39f, kStripBend = 0.271f * kStripScale,
                kStripEnds = 0.1305f * kStripScale, kStripLong = 0.997f; // the marker arrow's outline
constexpr int kStripMost = 24, kStripMission = 12; // at one time; fewer on a mission's route, which has markers of its own
constexpr int kStripSteps = 8;                   // points a strip covers at most

struct RoadPoint {
    float x, y, z, road;     // road: the route's own height, z the ground's once it is known
    float line[2], up[3];    // the way it runs, and the road's normal
    float from;              // metres from here to the end of the route
    int k;                   // which step of the route, counted from its end: it lies still while the game drops what is passed
    bool ground;
    std::uint64_t asked;     // when the ground was last asked for
};
struct {
    std::vector<RoadPoint> list; // furthest along the route first
    float left = 0.0f, speed = 0.0f, pace = 0.0f; // metres to go at the last look, and the speed then; pace: without its jumps
    std::uint64_t at = 0;
} g_road;
bool g_line_works = false;                           // the marker's code is as expected
std::atomic<bool> g_line_live{false};                // there is a line to draw

float line_reach(float pace) { return (std::min)(kLineReachMost, kLineReach + 2.0f * pace); }

// The turn that lays the marker flat on ground with the normal `up`, its tip along `line`.
void lay_flat(const float line[3], const float up[3], float turn[3])
{
    const double l = std::hypot(up[0], up[1], up[2]), n[3] = {up[0] / l, up[1] / l, up[2] / l};
    const double along = line[0] * n[0] + line[1] * n[1] + line[2] * n[2];
    double f[3] = {line[0] - along * n[0], line[1] - along * n[1], line[2] - along * n[2]};
    const double fl = std::hypot(f[0], f[1], f[2]);
    for (double& v : f)
        v /= fl;
    const double right[3] = {f[1] * n[2] - f[2] * n[1], f[2] * n[0] - f[0] * n[2], f[0] * n[1] - f[1] * n[0]};
    const double x = std::asin(std::clamp(-n[2], -1.0, 1.0)); // the arrow's back is its y axis, which points down
    const double z = std::hypot(n[0], n[1]) > 1e-4 ? std::atan2(n[0], -n[1]) : std::atan2(right[1], right[0]);
    const double a = std::cos(z) * right[0] + std::sin(z) * right[1], b = -std::sin(z) * right[0] + std::cos(z) * right[1];
    turn[0] = static_cast<float>(x);
    turn[1] = static_cast<float>(std::atan2(std::sin(x) * b - std::cos(x) * right[2], a));
    turn[2] = static_cast<float>(z);
}

// The points of the line on the whole of a route, `p` its places, the car being at `car`. False when the
// car is not on it. The points that lie already keep the ground found under them.
bool place_road(const std::vector<Point>& p, Point car, float speed, std::uint64_t now)
{
    const std::size_t n = p.size();
    if (n < 2)
        return false;
    std::vector<float> left(n); // metres from each place to the end
    for (std::size_t i = n - 1; i-- > 0;) {
        const float d = flat(p[i], p[i + 1]);
        if (!(d < 5000.0f))
            return false;
        left[i] = left[i + 1] + d;
    }
    float best = 30.0f, here = -1.0f;
    for (std::size_t i = 0; i + 1 < n && left[0] - left[i] < 400.0f; ++i) {
        const float dx = p[i + 1].x - p[i].x, dy = p[i + 1].y - p[i].y, l = dx * dx + dy * dy;
        const float t = l > 0.0f ? std::clamp(((car.x - p[i].x) * dx + (car.y - p[i].y) * dy) / l, 0.0f, 1.0f) : 0.0f;
        const float d = std::hypot(p[i].x + t * dx - car.x, p[i].y + t * dy - car.y) + (left[0] - left[i]) * 0.02f;
        if (d < best) {
            best = d;
            here = left[i] - t * (left[i] - left[i + 1]);
        }
    }
    if (here < 0.0f)
        return false;
    g_road.left = here;
    g_road.at = now;
    g_road.speed = speed > 0.0f && speed < 100.0f ? speed : 0.0f;
    g_road.pace += (g_road.speed - g_road.pace) * 0.3f;

    auto spot = [&](float from) { // the place so many metres before the end
        auto i = static_cast<std::size_t>(std::lower_bound(left.begin(), left.end(), from, std::greater<float>()) - left.begin());
        i = std::clamp<std::size_t>(i, 1, n - 1);
        const float l = left[i - 1] - left[i], t = l > 0.0f ? std::clamp((left[i - 1] - from) / l, 0.0f, 1.0f) : 1.0f;
        const Point a = p[i - 1], b = p[i];
        return Point{a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), a.z + t * (b.z - a.z)};
    };
    std::vector<RoadPoint> list;
    const std::vector<RoadPoint>& old = g_road.list;
    const float reach = line_reach(g_road.pace) + 25.0f, back = (std::min)(left[0], here + kLineBehind);
    for (int k = static_cast<int>(std::ceil((here - reach) / kStep)); static_cast<float>(k) * kStep < back; ++k) {
        const float from = static_cast<float>(k) * kStep;
        if (from < 5.0f)
            continue;
        const Point on = spot(from), before = spot(from + kStep), after = spot(from - kStep);
        RoadPoint a{};
        a.from = from, a.k = k;
        const float wide = std::clamp((std::min)(from, left[0] - from), 0.0f, kLineRound);
        for (int s = -4; s <= 4; ++s) {
            const Point q = spot(from + wide * static_cast<float>(s) / 4.0f);
            a.x += q.x / 9.0f, a.y += q.y / 9.0f;
        }
        a.z = a.road = (before.z + 2.0f * on.z + after.z) / 4.0f;
        const auto was = std::find_if(old.begin(), old.end(), [&](const RoadPoint& o) { return o.k == k && std::hypot(o.x - a.x, o.y - a.y) < 2.6f; });
        if (left[0] - from < kLineRound && was != old.end())
            a.x = was->x, a.y = was->y; // the game took the route before it away: it stays where it was
        const float dx = after.x - before.x, dy = after.y - before.y, length = std::hypot(dx, dy);
        if (!(length > 1.0f))
            continue; // it turns back here
        const float rise = (after.z - before.z) / length;
        a.line[0] = dx / length, a.line[1] = dy / length;
        a.up[0] = -a.line[0] * rise, a.up[1] = -a.line[1] * rise, a.up[2] = 1.0f; // the route's slope, until the road is known
        const auto same = std::find_if(old.begin(), old.end(), [&](const RoadPoint& o) { return std::hypot(o.x - a.x, o.y - a.y) < 0.3f && std::fabs(o.road - a.road) < 3.0f; });
        if (same != old.end()) {
            a.asked = same->asked;
            if (same->ground) {
                a.ground = true;
                a.z = same->z;
                std::memcpy(a.up, same->up, sizeof a.up);
            }
        } else if (std::any_of(old.begin(), old.end(), [&](const RoadPoint& o) { return o.asked && std::hypot(o.x - a.x, o.y - a.y) < kStep && std::fabs(o.road - a.road) < 3.0f; })) {
            a.asked = 1; // the route was planned anew and its points shifted: shown at once, without a gap
        }
        list.push_back(a);
    }
    if (!list.empty())
        for (const RoadPoint& o : old) // what the game has taken off its route behind the car
            if (const RoadPoint& l = list.back(); o.k == l.k + 1 && o.from < here + kLineBehind && std::hypot(o.x - l.x, o.y - l.y) < 4.5f)
                list.push_back(RoadPoint(o));
    g_road.list = std::move(list);
    return true;
}

struct Strip {
    const RoadPoint *far_end, *near_end;
    float ends[2][3], up[3], side, lift; // side: 1 the bend goes to the left of who drives along
};
struct StripMaker {
    const std::vector<RoadPoint>& list;
    float left, offset; // offset: of the ground from the route's own height, where the ground is not known
    int most;
    Strip out[kStripMost];
    int n = 0;
    const RoadPoint* point(int k) const
    {
        const int i = k - list.front().k;
        return i >= 0 && i < static_cast<int>(list.size()) && list[static_cast<std::size_t>(i)].k == k ? &list[static_cast<std::size_t>(i)] : nullptr;
    }
    float height(const RoadPoint& a) const { return a.ground ? a.z : a.road + offset; }
    // A strip from the near end over so many steps; in halves when one does not fit the road.
    void add(int from, int steps)
    {
        if (n >= most)
            return;
        const RoadPoint *a = point(from), *b = point(from - steps);
        if ((b && b->from > left) || ((!a || !b) && steps == 1)) // behind the car
            return;
        bool all = a && b;
        float side = 0.0f, off = 0.0f, sharp = 0.0f, high = 0.0f, low = 0.0f;
        if (all) {
            const float to[3] = {b->x - a->x, b->y - a->y, height(*b) - height(*a)}, l = std::hypot(to[0], to[1]);
            all = l > 0.5f * (steps > 1 ? kStep * static_cast<float>(steps) : 1.0f);
            float across[kStripSteps] = {};
            for (int i = 1; all && i < steps; ++i) {
                const RoadPoint* q = point(from - i);
                if (!q) {
                    all = false;
                    break;
                }
                const float dx = q->x - a->x, dy = q->y - a->y, u = (dx * to[0] + dy * to[1]) / l / l;
                across[i] = (dy * to[0] - dx * to[1]) / l;
                side += across[i];
                const float dz = height(*q) - height(*a) - u * to[2];
                high = (std::max)(high, dz), low = (std::min)(low, dz);
            }
            side = side >= 0.0f ? 1.0f : -1.0f;
            if (steps == 1) {
                const RoadPoint *c = point(from + 1), *d = point(from - 2);
                if (c && d)
                    side = (d->x - c->x) * (a->y - c->y) - (d->y - c->y) * (a->x - c->x) < 0.0f ? -1.0f : 1.0f;
            }
            for (int i = 1; i < steps; ++i) {
                const float more = across[i] * side - kStripBend * (1.0f - std::fabs(2.0f * static_cast<float>(i) / static_cast<float>(steps) - 1.0f));
                off = (std::max)(off, std::fabs(more)), sharp = (std::max)(sharp, more);
            }
        }
        if (steps > 1 && (!all || off > 0.25f || (steps <= 2 && sharp > 0.1f) || high > 0.08f || low < -0.15f)) {
            add(from, steps / 2);
            add(from - steps / 2, steps - steps / 2);
            return;
        }
        if (!all)
            return;
        for (int i = 0; i <= steps; ++i)
            if (const RoadPoint* q = point(from - i); q && !q->asked)
                return; // its ground is asked for in a frame or two: better late than at a wrong height
        Strip t{b, a, {{a->x, a->y, height(*a)}, {b->x, b->y, height(*b)}}, {}, side, high};
        if (a->from > left) { // it begins under the car
            if (left - b->from < 0.7f)
                return;
            int k = from;
            while (k - 1 > from - steps && point(k - 1)->from > left)
                --k;
            const RoadPoint *p = point(k), *q = point(k - 1);
            const float u = (p->from - left) / (p->from - q->from);
            t.ends[0][0] = p->x + u * (q->x - p->x);
            t.ends[0][1] = p->y + u * (q->y - p->y);
            t.ends[0][2] = height(*p) + u * (height(*q) - height(*p));
        }
        for (int i = 0; i < 3; ++i)
            t.up[i] = a->up[i] + b->up[i];
        out[n++] = t;
    }
    // All of them, nearest first, always cut at the same places of the route so that nothing moves.
    void run()
    {
        const int top = list.back().k, low = list.front().k;
        for (int c = (top - 1) / kStripSteps; c >= 0 && (c + 1) * kStripSteps > low && n < most; --c) {
            const int from = (std::min)(top, (c + 1) * kStripSteps), to = (std::max)(low, c * kStripSteps);
            if (from > to)
                add(from, from - to);
        }
    }
};

float road_offset()
{
    float sum = 0.0f;
    int known = 0;
    for (const RoadPoint& a : g_road.list)
        if (a.ground)
            sum += a.z - a.road, ++known;
    return known ? sum / static_cast<float>(known) : 0.0f;
}

// The marker for a strip. False when it is too short or too far to see.
bool pose_strip(const Strip& t, float left, float reach, std::uint32_t rgb, float strength, RoadMarker& m)
{
    const float d[3] = {t.ends[1][0] - t.ends[0][0], t.ends[1][1] - t.ends[0][1], t.ends[1][2] - t.ends[0][2]};
    const float ahead = left - (t.far_end->from + (std::min)(t.near_end->from, left)) / 2.0f;
    const float seen = (std::min)(1.0f, (reach - ahead) / 25.0f) * strength, l = std::hypot(d[0], d[1], d[2]);
    if (!(std::hypot(d[0], d[1]) > 0.3f) || !(seen > 0.02f))
        return false;
    const float f[3] = {d[0] / l, d[1] / l, d[2] / l};
    float up[3] = {t.up[0], t.up[1], t.up[2]}; // the road's normal, made square to the strip
    const float along = up[0] * f[0] + up[1] * f[1] + up[2] * f[2];
    for (int i = 0; i < 3; ++i)
        up[i] -= along * f[i];
    const float ul = std::hypot(up[0], up[1], up[2]);
    for (float& v : up)
        v /= ul;
    const float tip[3] = {(up[1] * f[2] - up[2] * f[1]) * t.side, (up[2] * f[0] - up[0] * f[2]) * t.side, (up[0] * f[1] - up[1] * f[0]) * t.side};
    m = {};
    lay_flat(tip, up, m.turn);
    for (int i = 0; i < 3; ++i)
        m.at[i] = (t.ends[0][i] + t.ends[1][i]) / 2.0f + tip[i] * kStripEnds + up[i] * (0.05f + t.lift);
    m.size[0] = m.size[3] = l / kStripLong;
    m.size[1] = kLineThick;
    m.size[2] = kStripScale;
    m.kind = kMarkerArrow;
    m.colour = (rgb & 0xFFFFFF) | static_cast<std::uint32_t>(seen * 255.0f) << 24;
    m.no_picture = kNoPicture;
    return true;
}
