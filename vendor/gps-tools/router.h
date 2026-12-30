// Corner-aware search over the game's junction graph (build 1.0.2.1). No Windows or game calls in here,
// so the same code runs in the game and in test/test_router.cpp.
//
// Like the game's own search it runs backwards, from the destination to the start. The game keeps one
// label per junction, which cannot tell from which road you arrive. Here a state is a junction plus the
// edge taken out of it, so every turn is counted exactly.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <unordered_set>
#include <vector>

namespace fc {

#pragma pack(push, 1)
struct Junction {            // 0x3C bytes
    float x, y, z;
    uint32_t flagsC, flags10;
    uint32_t id;             // 0x14: index << 16
    uint8_t pad18[0x0C];
    uint16_t speedHalf;      // 0x24: half float
    uint8_t pad26[5];
    uint8_t type;            // 0x2B
    uint8_t edgeCount;       // 0x2C
    uint8_t pad2D[2];
    uint8_t component;       // 0x2F
    uint32_t flags30;
    uint32_t node;           // 0x34: region | index << 16
    uint32_t firstEdge;      // 0x38
};
struct Edge {                // 0x14 bytes
    uint32_t target;         // junction id
    uint16_t length;
    uint8_t lanesA, lanesB, b8, b9;
    uint16_t turnMask;       // turns allowed at the junction this edge leads to; 0xFFFF = all
    uint32_t flags;
    uint16_t h10, h12;
};
struct Label {               // 0x0C bytes: the game's per-junction search result
    uint32_t cost, estimate;
    uint8_t next;            // edge to take towards the destination, 0xFF = none
    uint8_t next2;           // second edge when a junction is skipped, 0xFF = none
    uint8_t bits;            // bit 0: which label copy the next junction uses
    uint8_t padB;
};
#pragma pack(pop)
static_assert(sizeof(Junction) == 0x3C && sizeof(Edge) == 0x14 && sizeof(Label) == 0x0C, "layout");

struct Dir { float x, y; };

// What the search needs from its surroundings.
struct World {
    const Junction* junctions; uint32_t junctionCount;
    // Small roads (parks, yards, car parks): the game's routes end there but never come out of one onto a main road again.
    // open: junctions of small roads the route may leave, around a stop. passable: whether that is the only thing against an edge.
    std::vector<uint8_t> open;
    virtual bool passable(const Junction& to, const Edge& e) { (void)to; (void)e; return false; }
    bool opened(const Junction& to) const { const size_t j = size_t(&to - junctions); return j < open.size() && open[j]; }
    const Edge* edges;         uint32_t edgeCount;
    std::vector<float> heat;   // metres of each edge inside a wanted area; empty: there are none
    virtual bool allowed(const Junction& from, const Junction& to, const Edge& e, bool lenient) = 0;
    virtual uint32_t cost(const Junction& to, const Edge& e) = 0;   // the game's own cost of an edge
    virtual Dir direction(uint32_t junction, uint32_t edgeIndex) = 0; // unit vector leaving the junction
    // The real course of a road from its junction to the other end, as the map only has straight lines; false when it is not loaded.
    virtual bool shape(uint32_t junction, uint32_t edgeIndex, std::vector<Dir>& points) { (void)junction; (void)edgeIndex; (void)points; return false; }
    virtual ~World() {}
};

// A red wanted area.
struct HeatArea {
    float low[2], high[2], x, y, r; std::vector<Dir> edge;      // a circle when there is no outline
    bool has(float px, float py) const {
        if (px < low[0] || py < low[1] || px > high[0] || py > high[1]) return false;
        if (edge.empty()) return std::hypot(px - x, py - y) < r;
        bool in = false; for (size_t i = 0, k = edge.size() - 1; i < edge.size(); k = i++) if ((edge[i].y > py) != (edge[k].y > py) && px < (edge[k].x - edge[i].x) * (py - edge[i].y) / (edge[k].y - edge[i].y) + edge[i].x) in = !in;
        return in;
    }
    bool operator==(const HeatArea& o) const { return !memcmp(low, o.low, 8) && !memcmp(high, o.high, 8) && r == o.r && edge.size() == o.edge.size(); }
};

// Metres of every road inside an area, into w.heat; that stays empty without areas.
inline void heatMetres(World& w, const std::vector<HeatArea>& areas) {
    std::vector<float>& h = w.heat; h.clear(); if (areas.empty()) return;
    float low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f}; for (const HeatArea& a : areas) for (int i = 0; i < 2; i++) { low[i] = std::fmin(low[i], a.low[i]); high[i] = std::fmax(high[i], a.high[i]); }
    auto beside = [](const Junction& a, const Junction& b, const float l[2], const float r[2]) { return std::fmax(a.x, b.x) < l[0] || std::fmin(a.x, b.x) > r[0] || std::fmax(a.y, b.y) < l[1] || std::fmin(a.y, b.y) > r[1]; };
    h.assign(w.edgeCount, 0);
    for (uint32_t j = 0; j < w.junctionCount; j++) {
        const Junction& a = w.junctions[j]; if (uint64_t(a.firstEdge) + a.edgeCount > w.edgeCount) continue;
        for (uint32_t i = a.firstEdge; i < a.firstEdge + a.edgeCount; i++) {
            const Edge& e = w.edges[i]; const uint32_t t = e.target >> 16; if (t >= w.junctionCount) continue; const Junction& b = w.junctions[t]; if (beside(a, b, low, high)) continue;
            const int n = 1 + std::min(400, int(std::hypot(b.x - a.x, b.y - a.y) / 15)); int in = 0;
            for (int k = 0; k < n; k++) { const float f = (float(k) + 0.5f) / float(n), x = a.x + f * (b.x - a.x), y = a.y + f * (b.y - a.y); for (const HeatArea& o : areas) if (o.has(x, y)) { in++; break; } }
            h[i] = float(e.length) * float(in) / float(n);
        }
    }
}

struct Request {
    uint32_t start, goal;              // junction indices
    uint8_t  firstEdge = 0xFF;         // required first edge at the start (0xFF: any) ...
    uint32_t firstEdgePenalty = 0;     // ... or its price (0: not allowed at all)
    const uint8_t* lastEdges = nullptr; uint32_t lastEdgeCount = 0; uint32_t lastEdgePenalty = 0;
    bool     bannedTurnsAreHard = false;
    bool     lenient = false;
    uint32_t cornerCost = 0;           // in the game's cost units: 150 is one second of driving
    float    streetCost = 0;           // extra per metre that is not highway, so highways are preferred
    uint32_t lengthCost = 0;           // extra per metre of any road, to keep a route short
    float    heatCost = 0;             // extra per metre inside a wanted area
    uint32_t bannedTurnCost = 1125;    // same value as the game's cost function
    const uint8_t* via = nullptr; uint8_t viaAll = 0;   // per edge: bits of the places it passes; the route must collect all bits
    uint8_t     turns = 0;            // turning round is allowed on the roads marked in `via`, as at a dead end
    bool     passGoal = false;         // the route may go past the goal on its way to the places
    const float (*places)[2] = nullptr; // where they are, for places on one and the same edge: there the order along it counts
    bool     ordered = false;          // then viaAll is the number of places, and bit 0 has to be passed first, then bit 1, ...
};

struct Step { uint32_t junction; uint8_t edge; };   // edge: index in the junction's own edge list
struct Route { std::vector<Step> steps; uint32_t goal = 0; uint32_t cost = 0; };
struct Stats { float corners = 0; int sharp = 0; uint32_t length = 0, highway = 0; double drive = 0; float heat = 0; };   // metres; drive: the game's cost; heat: metres inside wanted areas

// 0 when going (nearly) straight on, 1 for a full corner. A corner split over two nearby
// junctions (45 + 45 degrees) also adds up to 1.
inline float cornerWeight(Dir in, Dir out) {        // both directions point away from the junction
    float c = -(in.x * out.x + in.y * out.y);
    c = c > 1 ? 1 : c < -1 ? -1 : c;
    float deg = std::acos(c) * 57.29578f;
    if (deg <= 20) return 0;
    if (deg >= 150) return 1.5f;
    return deg >= 70 ? 1.0f : (deg - 20) / 50;
}

// Highways are the roads the game drives at 55 mph or more: 24 m/s, 0x4E00 as a half float.
inline bool fast(const Junction& j) { return !(j.flags30 & 0x8000) && j.speedHalf >= 0x4E00 && j.speedHalf < 0x7C00; }

class Router {
public:
    static constexpr float kTurnRound = 1.5f;    // corners it counts for

    static constexpr uint32_t kNone = 0xFFFFFFFF;

    bool valid(const World& w, uint32_t j) const {
        return j < w.junctionCount && uint64_t(w.junctions[j].firstEdge) + w.junctions[j].edgeCount <= w.edgeCount;
    }

    // Index in b's list of the edge back to junction a.
    static int reverseEdge(const World& w, uint32_t a, const Edge& e, uint32_t b) {
        const Junction& jb = w.junctions[b];
        int any = -1;
        for (int k = 0; k < jb.edgeCount; k++) {
            const Edge& r = w.edges[jb.firstEdge + k];
            if (r.target != w.junctions[a].id) continue;
            if (r.length == e.length) return k;     // two roads can join the same pair of junctions
            if (any < 0) any = k;
        }
        return any;
    }

    float corner(World& w, uint32_t j, uint32_t inEdge, uint32_t outEdge) {
        if (inEdge == outEdge) return kTurnRound;
        if (w.junctions[j].edgeCount < 3) return 0;  // a bend in the road, not a junction
        const Edge* e = w.edges + w.junctions[j].firstEdge;
        if (fast(w.junctions[j])) {
            // Highways are made of 10 to 30 m pieces that zigzag where lanes split and join, so look
            // where the road goes over a longer stretch. Bends, lane changes and smooth ramps are free;
            // turning round across the median is not.
            bool in = fast(w.junctions[e[inEdge].target >> 16]), out = fast(w.junctions[e[outEdge].target >> 16]);
            if (in || out) {
                float c = cornerWeight(farDirection(w, j, inEdge), farDirection(w, j, outEdge));
                return c < (in && out ? 0.8f : 0.5f) ? 0 : c;      // 60 or 45 degrees
            }
        }
        return cornerWeight(w.direction(j, inEdge), w.direction(j, outEdge));
    }

    // Where the road is 80 m further on, keeping as straight as it can.
    Dir farDirection(World& w, uint32_t j, uint32_t i) {
        const uint32_t own = w.junctionCount - 2;    // the last two junctions belong to the current request
        const Junction& a = w.junctions[j]; uint32_t id = a.firstEdge + i, at = w.edges[id].target >> 16, prev = j;
        if (farFor_ != w.edges || farKnown_.size() != w.edgeCount) { farFor_ = w.edges; farKnown_.assign(w.edgeCount, 0); far_.resize(w.edgeCount); }
        if (j < own && farKnown_[id]) return far_[id];
        float x = 0, y = 0, d = 0; bool keep = j < own;
        for (int hop = 0; hop < 24; hop++) {
            keep = keep && at < own;
            if (!valid(w, at)) break;
            const Junction& b = w.junctions[at]; x = b.x - a.x; y = b.y - a.y; d = std::sqrt(x * x + y * y);
            if (d >= 80) break;
            uint32_t best = kNone; float most = 0;   // never more than 90 degrees off
            for (uint32_t k = 0; k < b.edgeCount; k++) {
                uint32_t t = w.edges[b.firstEdge + k].target >> 16; if (t == prev || t == j || t >= w.junctionCount) continue;
                float nx = w.junctions[t].x - b.x, ny = w.junctions[t].y - b.y, l = std::sqrt(nx * nx + ny * ny);
                float c = l > 0.1f && d > 0.1f ? (nx * x + ny * y) / (l * d) : 0;
                if (c > most) { most = c; best = t; }
            }
            if (best == kNone) break;
            prev = at; at = best;
        }
        Dir r = d > 0.1f ? Dir{x / d, y / d} : w.direction(j, i);
        if (keep) { farKnown_[id] = 1; far_[id] = r; }
        return r;
    }

    bool find(World& w, const Request& rq, Route& out) {
        out.steps.clear();
        if (!valid(w, rq.start) || !valid(w, rq.goal) || rq.start == rq.goal) return false;
        const uint32_t states = w.edgeCount * (rq.viaAll + 1u);      // one layer for each set of places passed so far; ordered: for each number of them
        if (seen_.size() < states) { seen_.assign(states, 0); st_.resize(states); gen_ = 0; }
        if (++gen_ == 0) { std::fill(seen_.begin(), seen_.end(), 0); gen_ = 1; }
        heap_.clear();

        const Junction& g = w.junctions[rq.goal];
        for (uint32_t i = 0; i < g.edgeCount; i++) {
            uint32_t c = 0;
            if (rq.lastEdgeCount && !std::memchr(rq.lastEdges, int(i), rq.lastEdgeCount)) {
                if (!rq.lastEdgePenalty) continue;
                c = rq.lastEdgePenalty;
            }
            relax(w, rq, rq.goal, i, c, kNone, 0);
        }

        const uint32_t startFirst = w.junctions[rq.start].firstEdge;
        while (!heap_.empty()) {
            HeapItem top = pop();
            State& s = st_[top.edge];
            if (s.done || top.cost != s.price) continue;
            s.done = true;
            const uint32_t edge = top.edge % w.edgeCount, passed = top.edge / w.edgeCount;
            uint32_t y = s.junction, k = edge - w.junctions[y].firstEdge;
            if (y == rq.start && edge >= startFirst && passed == rq.viaAll) { build(w, rq, top.edge, out); return true; }

            const Junction& jy = w.junctions[y];
            for (uint32_t i = 0; i < jy.edgeCount; i++) {
                // No turning round on the spot, except at a place to pass: in a dead end or, with `turns`, on an ordinary road.
                if (i == k && !(rq.viaAll && (jy.edgeCount == 1 || ((rq.turns & rq.via[edge]) && !fast(jy))))) continue;
                relax(w, rq, y, i, s.cost + uint32_t(rq.cornerCost * corner(w, y, i, k)), top.edge, passed);
            }
        }
        return false;
    }

    Stats measure(World& w, const Route& r) {
        Stats s;
        for (size_t n = 0; n < r.steps.size(); n++) {
            const Junction& j = w.junctions[r.steps[n].junction];
            const Edge& e = w.edges[j.firstEdge + r.steps[n].edge];
            uint32_t b = e.target >> 16;
            s.length += e.length; if (!w.heat.empty()) s.heat += w.heat[j.firstEdge + r.steps[n].edge];
            if (fast(j) && fast(w.junctions[b])) s.highway += e.length;
            int in = reverseEdge(w, r.steps[n].junction, e, b);
            if (in < 0) continue;
            s.drive += w.cost(j, w.edges[w.junctions[b].firstEdge + in]);
            if (n + 1 == r.steps.size()) break;
            float c = corner(w, b, in, r.steps[n + 1].edge);
            s.corners += c; s.sharp += c >= 0.5f;
        }
        return s;
    }

    // What find() minimises, apart from penalties for banned turns. Lower is better.
    static double score(const Stats& s, float cornerCost, float streetCost, float heatCost = 0) {
        return s.drive + double(cornerCost) * s.corners + double(streetCost) * (s.length - s.highway) + double(heatCost) * s.heat;
    }

    // The best route (see score) that is at most `limit` metres and passes `fits`. If the best one is too
    // long, metres get dearer until one fits, then a bit cheaper again to see if a better one does too.
    // Returns null and the route, or why the game's own route should stay.
    template <class Fits> const char* plan(World& w, Request rq, const Stats& game, uint32_t limit, Fits fits, Route& best, Stats& bs) {
        const double old = score(game, float(rq.cornerCost), rq.streetCost, rq.heatCost), enough = rq.cornerCost * 0.25;
        double top = 0; bool have = false; const char* why = "no route found"; Route r;
        auto attempt = [&](uint32_t perMetre) {      // true when the route fits
            rq.lengthCost = perMetre;
            if (!find(w, rq, r)) return false;
            Stats s = measure(w, r);
            if (s.length > limit) { why = "detour too long"; return false; }
            if (!fits(r)) { why = "route too long to load"; return false; }
            double gain = old - score(s, float(rq.cornerCost), rq.streetCost, rq.heatCost);
            if (gain > 0 && gain >= enough) { if (!have || gain > top) { have = true; top = gain; best = r; bs = s; } }
            else if (!have) why = "already the best";
            return true;
        };
        if (!attempt(0)) {
            uint32_t low = 0, high = 0;
            for (uint32_t c : {10u, 30u, 90u, 270u}) {
                if (rq.viaAll && c != 30 && c != 270) continue;          // detours take longer to search: fewer tries
                if (attempt(c)) { high = c; break; } low = c; }
            if (high && !rq.viaAll) for (int i = 0; i < 2; i++) { uint32_t mid = (low + high) / 2; if (attempt(mid)) high = mid; else low = mid; }
        }
        return have ? nullptr : why;
    }

    // Junctions on some way from start to goal: 1 = can be reached from the start, 2 = leads to the goal, 3 = both.
    // Car parks and islands that are not connected drop out. Does not look at turns.
    static void connect(World& w, uint32_t start, uint32_t goal, bool lenient, std::vector<uint8_t>& on) {
        on.assign(w.junctionCount, 0); std::vector<uint32_t> todo;
        for (uint8_t bit : {uint8_t(2), uint8_t(1)}) {
            uint32_t from = bit == 2 ? goal : start; todo.assign(1, from); on[from] |= bit;
            while (!todo.empty()) {
                uint32_t j = todo.back(); todo.pop_back(); const Junction& a = w.junctions[j];
                if (uint64_t(a.firstEdge) + a.edgeCount > w.edgeCount) continue;
                for (uint32_t i = a.firstEdge; i < a.firstEdge + a.edgeCount; i++) {
                    uint32_t t = w.edges[i].target >> 16; if (t >= w.junctionCount || (on[t] & bit)) continue;
                    // An edge of x to z tells whether z to x can be driven, as the search runs backwards.
                    int back = bit == 1 ? reverseEdge(w, j, w.edges[i], t) : 0; if (back < 0) continue;
                    if (bit == 2 ? !w.allowed(a, w.junctions[t], w.edges[i], lenient) : !w.allowed(w.junctions[t], a, w.edges[w.junctions[t].firstEdge + back], lenient)) continue;
                    on[t] |= bit; todo.push_back(t);
                }
            }
        }
    }

    // How far (x, y) is from a road, and how far along it from the junction. More than `far` away: only that it is.
    static float roadDistance(World& w, uint32_t j, uint32_t i, float x, float y, float far, float* along = nullptr) {
        const Junction& a = w.junctions[j]; const Edge& e = w.edges[a.firstEdge + i]; const uint32_t t = e.target >> 16; const Junction& b = w.junctions[t];
        const auto piece = [&](Dir p, Dir q, float& f) {
            const float bx = q.x - p.x, by = q.y - p.y, px = x - p.x, py = y - p.y, l = bx * bx + by * by;
            f = l > 0 ? std::fmin(1.f, std::fmax(0.f, (px * bx + py * by) / l)) : 0; return std::hypot(px - f * bx, py - f * by);
        };
        const float chord = std::hypot(b.x - a.x, b.y - a.y), length = std::fmax(chord, float(e.length)); float f = 0, d = piece({a.x, a.y}, {b.x, b.y}, f);
        if (along) *along = f * length;
        if (length < chord + 1) return d;                                        // straight
        const float round = std::hypot(x - a.x, y - a.y) + std::hypot(x - b.x, y - b.y) - length;      // a road this long comes no nearer than half of it
        if (round / 2 > far) return round / 2;
        std::vector<Dir> p; bool turned = false;
        if (!w.shape(j, i, p)) { const int back = reverseEdge(w, j, e, t); p.clear(); turned = back >= 0 && w.shape(t, uint32_t(back), p); if (!turned) p.clear(); }
        float whole = 0; for (size_t n = 0; n + 1 < p.size(); n++) whole += std::hypot(p[n + 1].x - p[n].x, p[n + 1].y - p[n].y);
        if (whole < length * 0.9f) return round <= 10 ? std::fmin(d, 15 + d / 20) : d;             // not loaded, but long enough to come past here: only a road known to be nearer wins
        float done = 0, at = 0; d = 1e9f;
        for (size_t n = 0; n + 1 < p.size(); n++) {
            const float q = piece(p[n], p[n + 1], f), l = std::hypot(p[n + 1].x - p[n].x, p[n + 1].y - p[n].y);
            if (q < d) { d = q; at = done + f * l; }
            done += l;
        }
        if (along) *along = turned ? done - at : at;
        return d;
    }

    // Whether the route comes within `radius` of (x, y) on the way to the place `next`, with more than `rest` metres still to go in all.
    static bool passes(World& w, const Route& r, float x, float y, float radius, float rest, Dir next) {
        float left = 0; for (const Step& s : r.steps) left += w.edges[w.junctions[s.junction].firstEdge + s.edge].length;
        for (const Step& s : r.steps) {
            const float length = w.edges[w.junctions[s.junction].firstEdge + s.edge].length; float along = 0, stop = 0;
            const bool there = roadDistance(w, s.junction, s.edge, next.x, next.y, radius, &stop) < radius;
            if (left > rest && roadDistance(w, s.junction, s.edge, x, y, radius, &along) < radius && left - along > rest && !(there && stop < along)) return true;
            if (there) return false;
            left -= length;
        }
        return false;
    }

    // Both ends of the nearest road a car can use, whether or not the route can get there and away. Returns the distance, negative without one.
    static float nearestRoad(World& w, float x, float y, uint32_t (&ends)[2]) {
        float best = -1;
        for (uint32_t j = 0; j < w.junctionCount; j++) {
            const Junction& a = w.junctions[j]; if (uint64_t(a.firstEdge) + a.edgeCount > w.edgeCount) continue;
            for (uint32_t i = a.firstEdge; i < a.firstEdge + a.edgeCount; i++) {
                const uint32_t t = w.edges[i].target >> 16; if (t >= w.junctionCount) continue;
                const float d = roadDistance(w, j, i - a.firstEdge, x, y, best < 0 ? 1e9f : best);
                if ((best >= 0 && d >= best) || !w.passable(w.junctions[t], w.edges[i])) continue;
                best = d; ends[0] = j; ends[1] = t;
            }
        }
        return best;
    }

    // Metres by road from every place to every other one, a place being the nearest road a car can use. Huge where no road leads. Turning
    // round at a place is fine, as the routes past stops do, and so is leaving a small road.
    static std::vector<std::vector<float>> roadLengths(World& w, const std::vector<Dir>& places, size_t from = SIZE_MAX) {      // from: only of the first so many
        struct Arc { uint32_t to; float length; }; const size_t n = places.size(); const uint32_t count = w.junctionCount;
        std::vector<uint32_t> first(count + 1, 0); std::vector<Arc> arcs; std::vector<std::pair<uint32_t, Arc>> all; all.reserve(w.edgeCount);
        for (uint32_t j = 0; j < count; j++) {            // an edge from j to t says whether one can drive from t to j
            const Junction& a = w.junctions[j]; if (uint64_t(a.firstEdge) + a.edgeCount > w.edgeCount) continue;
            for (uint32_t i = a.firstEdge; i < a.firstEdge + a.edgeCount; i++) { const uint32_t t = w.edges[i].target >> 16; if (t < count && w.passable(w.junctions[t], w.edges[i])) all.push_back({t, {j, float(w.edges[i].length)}}); }
        }
        for (auto& x : all) first[x.first + 1]++;
        for (uint32_t j = 0; j < count; j++) first[j + 1] += first[j];
        arcs.resize(all.size()); { std::vector<uint32_t> at(first.begin(), first.end() - 1); for (auto& x : all) arcs[at[x.first]++] = x.second; }
        auto joined = [&](uint32_t a, uint32_t b) { for (uint32_t i = first[a]; i < first[a + 1]; i++) if (arcs[i].to == b) return true; return false; };
        struct End { uint32_t junction; float length; bool out, in; }; std::vector<std::vector<End>> ends(n);
        for (size_t p = 0; p < n; p++) {
            uint32_t e[2] = {}; if (nearestRoad(w, places[p].x, places[p].y, e) < 0) continue;
            for (int k = 0; k < 2; k++) { const Junction& j = w.junctions[e[k]]; ends[p].push_back({e[k], std::hypot(j.x - places[p].x, j.y - places[p].y), joined(e[1 - k], e[k]), joined(e[k], e[1 - k])}); }
        }
        std::vector<std::vector<float>> d(n, std::vector<float>(n, 1e6f)); std::vector<float> best;      // no road: 1000 km, small enough for a float to keep the metres of the others
        for (size_t p = 0; p < n && p < from; p++) {
            best.assign(count, 1e9f); std::vector<std::pair<float, uint32_t>> heap; auto later = [](const std::pair<float, uint32_t>& a, const std::pair<float, uint32_t>& b) { return a.first > b.first; };
            auto reach = [&](uint32_t j, float l) { if (l < best[j]) { best[j] = l; heap.push_back({l, j}); std::push_heap(heap.begin(), heap.end(), later); } };
            for (const End& e : ends[p]) if (e.out) reach(e.junction, e.length);
            while (!heap.empty()) {
                std::pop_heap(heap.begin(), heap.end(), later); const auto at = heap.back(); heap.pop_back(); if (at.first > best[at.second]) continue;
                for (uint32_t i = first[at.second]; i < first[at.second + 1]; i++) reach(arcs[i].to, at.first + arcs[i].length);
            }
            for (size_t q = 0; q < n; q++) {
                for (const End& e : ends[q]) if (e.in) d[p][q] = std::fmin(d[p][q], best[e.junction] + e.length);
                if (ends[p].size() == 2 && ends[q].size() == 2 && ((ends[p][0].junction == ends[q][0].junction && ends[p][1].junction == ends[q][1].junction) || (ends[p][0].junction == ends[q][1].junction && ends[p][1].junction == ends[q][0].junction))) {      // on one and the same road
                    const End& e = std::hypot(w.junctions[ends[p][0].junction].x - places[q].x, w.junctions[ends[p][0].junction].y - places[q].y) < ends[p][0].length ? ends[p][0] : ends[p][1];
                    if (e.out) d[p][q] = std::fmin(d[p][q], std::hypot(places[p].x - places[q].x, places[p].y - places[q].y));
                }
            }
            d[p][p] = 0;
        }
        return d;
    }

    // The order of places 1, 2, ... with the shortest way from place 0 past all of them. keepLast: the last one stays the last. At most 16 places.
    static std::vector<int> shortestOrder(const std::vector<std::vector<float>>& d, bool keepLast) {
        const int n = int(d.size()) - 1; if (n < 1 || n > 15) return {};
        const uint32_t sets = 1u << n; std::vector<float> cost(size_t(sets) * n, 1e12f); std::vector<int8_t> before(size_t(sets) * n, -1);
        for (int i = 0; i < n; i++) cost[size_t(1u << i) * n + i] = d[0][i + 1];
        for (uint32_t set = 1; set < sets; set++) for (int i = 0; i < n; i++) {
            const float c = cost[size_t(set) * n + i]; if (!(set >> i & 1) || c >= 1e12f) continue;
            for (int k = 0; k < n; k++) if (!(set >> k & 1)) { const size_t to = size_t(set | 1u << k) * n + k; const float l = c + d[i + 1][k + 1]; if (l < cost[to]) { cost[to] = l; before[to] = int8_t(i); } }
        }
        int last = n - 1; if (!keepLast) for (int i = 0; i < n; i++) if (cost[size_t(sets - 1) * n + i] < cost[size_t(sets - 1) * n + last]) last = i;
        std::vector<int> order; for (uint32_t set = sets - 1; last >= 0;) { order.insert(order.begin(), last + 1); const int b = before[size_t(set) * n + last]; set &= ~(1u << last); last = b; }
        return order;
    }
    static float orderLength(const std::vector<std::vector<float>>& d, const std::vector<int>& order) { float l = 0; int at = 0; for (int i : order) { l += d[at][i]; at = i; } return l; }

    // The roads one can always get to and away from again: 3 in `on`. All that go both ways with a highway near the start or, without one, with the start.
    static void mainRoads(World& w, uint32_t start, bool lenient, std::vector<uint8_t>& on) {
        const Junction& s = w.junctions[start]; std::vector<std::pair<float, uint32_t>> near;
        for (uint32_t j = 0; j + 2 < w.junctionCount; j++) if (fast(w.junctions[j])) near.push_back({std::hypot(w.junctions[j].x - s.x, w.junctions[j].y - s.y), j});
        const size_t tries = std::min<size_t>(near.size(), 3); std::partial_sort(near.begin(), near.begin() + tries, near.end());
        for (size_t n = 0; n < tries; n++) {
            connect(w, near[n].second, near[n].second, lenient, on);
            if (size_t(std::count(on.begin(), on.end(), 3)) > w.junctionCount / 10) return;      // not a loose piece of road
        }
        connect(w, start, start, lenient, on);
    }

    // Lets the route leave the small roads around `junction`: all that are joined to it up to the main roads (3 in `on`).
    static void openUp(World& w, const std::vector<uint8_t>& on, uint32_t junction) {
        w.open.resize(w.junctionCount); if (junction >= w.junctionCount || on[junction] == 3 || w.open[junction]) return;
        std::vector<uint32_t> todo{junction}; w.open[junction] = 1;
        for (size_t n = 0; n < todo.size() && n < 5000; n++) {
            const Junction& a = w.junctions[todo[n]]; if (uint64_t(a.firstEdge) + a.edgeCount > w.edgeCount) continue;
            for (uint32_t i = a.firstEdge; i < a.firstEdge + a.edgeCount; i++) {
                const uint32_t t = w.edges[i].target >> 16; if (t >= w.junctionCount || w.open[t] || on[t] == 3) continue;
                w.open[t] = 1; todo.push_back(t);
            }
        }
    }

    // Marks the roads that pass (x, y) in `via`: those at most `margin` metres further away than the nearest one.
    // Returns the distance to the nearest road the player may use, or a negative number.
    static float mark(World& w, float x, float y, float margin, bool lenient, uint8_t bit, const std::vector<uint8_t>& on, std::vector<uint8_t>& via) {
        via.resize(w.edgeCount); std::vector<std::pair<uint32_t, float>> near; float best = 1e9f;
        for (uint32_t j = 0; j < w.junctionCount; j++) {      // also the roads on both sides of the start and the goal
            const Junction& a = w.junctions[j]; if (!on[j] || uint64_t(a.firstEdge) + a.edgeCount > w.edgeCount) continue;
            for (uint32_t i = a.firstEdge; i < a.firstEdge + a.edgeCount; i++) {
                uint32_t t = w.edges[i].target >> 16; if (t >= w.junctionCount) continue;
                const Junction& b = w.junctions[t]; const float d = roadDistance(w, j, i - a.firstEdge, x, y, best + margin); if (d > best + margin) continue;
                int back = reverseEdge(w, j, w.edges[i], t);                          // drivable t to j, or j to t?
                if (!((on[t] & 1) && (on[j] & 2) && w.allowed(a, b, w.edges[i], lenient))
                    && !(back >= 0 && (on[j] & 1) && (on[t] & 2) && w.allowed(b, a, w.edges[b.firstEdge + back], lenient))) continue;
                if (d < best) best = d;
                near.push_back({i, d});
            }
        }
        for (auto& n : near) if (n.second <= best + margin) via[n.first] |= bit;
        return near.empty() ? -1 : best;
    }

    // Reads the route the game left in its labels.
    bool fromLabels(const World& w, const Label* a, const Label* b, uint32_t start, uint32_t goal, Route& out) {
        out.steps.clear(); out.goal = goal;
        if (!valid(w, start) || !valid(w, goal)) return false;
        const Label* l = a[start].cost <= b[start].cost ? &a[start] : &b[start];
        out.cost = l->cost;
        uint32_t j = start; uint8_t e = l->next, bits = l->bits;
        for (int guard = 0; guard < 65000; guard++) {
            if (j == goal && e == 0xFF) return !out.steps.empty();
            if (e >= w.junctions[j].edgeCount) return false;
            out.steps.push_back({j, e});
            j = w.edges[w.junctions[j].firstEdge + e].target >> 16;
            if (!valid(w, j)) return false;
            const Label* n = (bits & 1) ? &b[j] : &a[j];
            if (l->next2 != 0xFF) { e = l->next2; bits = (l->bits >> 1) & 1; }
            else { e = n->next; bits = n->bits; }
            l = n;
        }
        return false;
    }

    // Which label copy each visit uses, and whether it also carries the edge of the junction after it (next2).
    // Reading a route: the edge out of a junction is the previous label's next2 if it has one, else its own next. So visits can
    // share a label where the previous ones tell them apart; that is how a road can be used three times with two copies.
    // Visit n is the goal. Returns false if it does not fit.
    static bool assign(const Route& r, std::vector<uint8_t>& copy, std::vector<uint8_t>& over) {
        const int n = int(r.steps.size()); if (!n) return false;
        auto junction = [&](int t) { return t < n ? r.steps[t].junction : r.goal; }; auto edge = [&](int t) { return t < n ? r.steps[t].edge : uint8_t(0xFF); };
        std::vector<std::pair<uint32_t, int>> by(n + 1); for (int t = 0; t <= n; t++) by[t] = {junction(t), t};
        std::sort(by.begin(), by.end());
        copy.assign(n + 1, 0); over.assign(n + 1, 0); std::vector<int> next(n + 1, -1), first(n + 1), many(n + 1); bool simple = true;      // next: the other visits, in a ring
        for (int a = 0, b; a <= n; a = b) {
            for (b = a; b <= n && by[b].first == by[a].first; b++) {}
            if (b - a > 4) return false;
            simple &= b - a < 3;
            for (int k = a; k < b; k++) { const int t = by[k].second; next[t] = by[k + 1 < b ? k + 1 : a].second; first[t] = by[a].second; many[t] = b - a; copy[t] = uint8_t(k - a > 1 ? 1 : k - a); }
        }
        if (simple) return true;
        // Junction by junction in the order of the first visits, so what depends on each other is close together.
        std::vector<int> open; std::vector<uint8_t> known(n + 1, 0);
        for (int t = 0; t <= n; t++) if (first[t] == t) { int u = t; do { if (many[u] > 2 || (u + 1 < n && many[u + 1] > 2)) open.push_back(u); else known[u] = 1; u = next[u]; } while (u != t); }
        auto agree = [&](int t, int u) {                     // two visits of one junction; what is not known yet counts as fine
            if (!known[t] || !known[u] || copy[t] != copy[u]) return true;
            if (t < n && u < n) {
                if (over[t] != over[u]) return false;
                if (over[t] && (edge(t + 1) != edge(u + 1) || (t + 2 <= n && u + 2 <= n && known[t + 2] && known[u + 2] && copy[t + 2] != copy[u + 2]))) return false;
            }
            if ((t && !known[t - 1]) || (u && !known[u - 1]) || (t && over[t - 1]) || (u && over[u - 1])) return true;
            return edge(t) == edge(u) && (t >= n || u >= n || !known[t + 1] || !known[u + 1] || copy[t + 1] == copy[u + 1]);
        };
        auto alone = [&](int t) { for (int u = next[t]; u != t; u = next[u]) if (!known[u] || copy[u] == copy[t]) return false; return known[t] != 0; };
        auto fine = [&](int p) {
            for (int t = p - 2; t <= p + 1; t++) if (t >= 0 && t + 1 < n) for (int v = t, w = 0; w < many[t]; w++, v = next[v]) if (v + 1 < n && known[v] && over[v] && alone(v) && alone(v + 1)) return false;      // carries an edge for nothing
            for (int t = p - 2; t <= p + 1; t++) if (t >= 0 && t <= n) for (int u = next[t]; u != t; u = next[u]) if (!agree(t, u)) return false;
            return true;
        };
        // Dead ends are remembered by the choices that still matter for what comes, so a long road does not repeat them.
        std::vector<int> value(open.size()), at(n + 1, -1), matters(n + 1, -1);
        for (int k = 0; k < int(open.size()); k++) at[open[k]] = k;
        for (int t = 0; t <= n; t++) if (many[t] > 2 && first[t] == t) for (int last = -1, put = 0; put < 2; put++) {
            int u = t; do { for (int p = u - 1; p <= u + 2; p++) if (p >= 0 && p <= n) { if (put) matters[p] = std::max(matters[p], last); else last = std::max(last, at[p]); } u = next[u]; } while (u != t);
        }
        std::vector<uint64_t> key(open.size()); std::unordered_set<uint64_t> dead;
        auto keyOf = [&](int k) {
            uint64_t h = uint64_t(k) * 0x9E3779B97F4A7C15ull;
            for (int i = k - 1; i >= 0; i--) if (matters[open[i]] >= k) { h = (h ^ uint64_t(i * 4 + value[i] + 1)) * 0xFF51AFD7ED558CCDull; h ^= h >> 32; }
            return h;
        };
        // On a road used there, back and there again one pattern fits: at every other junction the two passes the same way share a copy,
        // at the ones between the way back shares one of theirs. Tried first, starting with either; then anything.
        std::vector<uint8_t> hint[2]; for (auto& h : hint) h.assign(n + 1, 0);
        for (int i = 0, run = 0; i < int(open.size()); i++) {
            const int t = open[i]; if (first[t] != t) continue;
            if (many[t] != 3) { run = 0; continue; }
            const int v[3] = {t, next[t], next[next[t]]}; int back = 1; for (int x = 0; x < 3; x++) if (edge(v[(x + 1) % 3]) == edge(v[(x + 2) % 3])) back = x;
            const int one = back == 0 ? 1 : 0, two = back == 2 ? 1 : 2;
            for (int phase = 0; phase < 2; phase++) {
                uint8_t* h = hint[phase].data();
                if ((run + phase) & 1) { h[v[back]] = uint8_t(2 + (back != 0)); h[v[one]] = h[v[two]] = back == 0; }
                else { h[v[back]] = h[v[one]] = 0; h[v[two]] = 3; }
            }
            run++;
        }
        for (int go = 0; go < 3; go++) {
        int budget = go < 2 ? 15000 : 60000; bool out = false; dead.clear(); value.assign(open.size(), -1); for (int t : open) known[t] = 0;
        for (int k = 0; k < int(open.size());) {
            if (--budget < 0) { out = true; break; }
            const int t = open[k]; known[t] = 0;
            if (value[k] < 0 && dead.count(key[k] = keyOf(k))) value[k] = 3;
            if (++value[k] > 3) { dead.insert(key[k]); value[k] = -1; if (--k < 0) return false; continue; }
            const int h = go < 2 ? hint[go][t] : 0, pick = !value[k] ? h : value[k] <= h ? value[k] - 1 : value[k];
            const uint8_t c = pick & 1, o = uint8_t(pick >> 1);
            if ((many[t] < 3 && c) || (first[t] == t && c) || (o && (t + 1 >= n || many[t + 1] < 3))) continue;      // the two copies are alike, so the first visit takes the first one (the game starts there too); nothing to tell apart
            if (many[t] >= 3) copy[t] = c;
            over[t] = o; known[t] = 1;
            if (fine(t)) k++;
        }
        if (!out) return true;
        }
        return false;
    }

    // Whether toLabels can write it: junctions passed twice always, three or four times mostly.
    // A line through at most `room` of the points: which ones stay. Leaves points out on straight bits of road, as little off the road as possible
    // and from the far end on. free: may go, plain: may lie next to a gap. All of them when it cannot be done.
    struct RoadPoint { float x, y, z; bool free, plain; };
    static std::vector<uint32_t> thin(const std::vector<RoadPoint>& p, size_t room, float* off = nullptr) {
        const uint32_t n = uint32_t(p.size()); std::vector<uint32_t> keep;
        auto away = [&](uint32_t a, uint32_t b, uint32_t k) {      // from point k to the straight line between a and b
            const float vx = p[b].x - p[a].x, vy = p[b].y - p[a].y, vz = p[b].z - p[a].z, l = vx * vx + vy * vy + vz * vz; float t = l > 0 ? ((p[k].x - p[a].x) * vx + (p[k].y - p[a].y) * vy + (p[k].z - p[a].z) * vz) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
            const float dx = p[k].x - p[a].x - t * vx, dy = p[k].y - p[a].y - t * vy, dz = p[k].z - p[a].z - t * vz; return std::sqrt(dx * dx + dy * dy + dz * dz);
        };
        for (float most : {0.5f, 1.f, 2.f, 4.f, 8.f, 16.f}) {
            size_t left = n; keep.assign(1, n - 1);
            for (uint32_t i = n - 1; i > 0;) {
                uint32_t to = i - 1;
                if (left > room && p[i].plain) for (uint32_t j = i - 1; j-- > 0 && p[j + 1].free;) {
                    const float dx = p[i].x - p[j].x, dy = p[i].y - p[j].y; if (dx * dx + dy * dy > 80 * 80) break;
                    bool ok = p[j].plain; for (uint32_t k = j + 1; ok && k < i; k++) ok = away(j, i, k) <= most;
                    if (ok) to = j;
                }
                left -= i - to - 1; keep.push_back(to); i = to;
            }
            if (left <= room) { if (off) *off = n > room ? most : 0; std::reverse(keep.begin(), keep.end()); return keep; }
        }
        keep.resize(n); for (uint32_t i = 0; i < n; i++) keep[i] = i; return keep;
    }

    static bool writable(const Route& r) { std::vector<uint8_t> copy, over; return assign(r, copy, over); }

    // Writes a route into the game's labels. Returns false, with nothing written, if they cannot hold it.
    bool toLabels(const Route& r, Label* a, Label* b) {
        std::vector<uint8_t> copy, over; if (!assign(r, copy, over)) return false;
        const size_t n = r.steps.size(); const uint32_t start = r.steps[0].junction;
        auto label = [&](size_t t) -> Label& { return (copy[t] ? b : a)[t < n ? r.steps[t].junction : r.goal]; };
        a[r.goal].next = a[r.goal].next2 = b[r.goal].next = b[r.goal].next2 = 0xFF;
        // The game starts from the cheaper copy, after adding the price of a first edge it did not ask for: leave room for that.
        b[start].cost = b[start].estimate = 0x7FFFFFFF;
        for (size_t t = 0; t < n; t++) {
            Label& l = label(t);
            if (!(copy[t] && r.steps[t].junction == start)) l.cost = l.estimate = r.cost;
            l.next = r.steps[t].edge; l.next2 = 0xFF; l.bits = 0;
        }
        for (size_t t = 0; t <= n; t++) {
            Label& l = label(t);
            if (!t || !over[t - 1]) { l.next = t < n ? r.steps[t].edge : 0xFF; if (t < n) l.bits |= copy[t + 1]; }
            if (t < n && over[t]) { l.next2 = r.steps[t + 1].edge; l.bits |= uint8_t(copy[t + 2] << 1); }
        }
        return true;
    }

private:
    // cost: total up to here. price: cost plus what starting here would add; only used at the start.
    struct State { uint32_t cost, price, from, junction; bool done; };
    struct HeapItem { uint32_t cost, edge; };
    std::vector<uint32_t> seen_;
    std::vector<State> st_;
    std::vector<HeapItem> heap_;
    uint32_t gen_ = 0;
    const Edge* farFor_ = nullptr; std::vector<uint8_t> farKnown_; std::vector<Dir> far_;

    // Extends the route at x backwards over x's edge i, to the junction before it.
    void relax(World& w, const Request& rq, uint32_t x, uint32_t i, uint32_t cost, uint32_t from, uint32_t passed) {
        const Junction& jx = w.junctions[x];
        const Edge& e = w.edges[jx.firstEdge + i];
        uint32_t z = e.target >> 16;
        if (!valid(w, z) || (z == rq.goal && !(rq.viaAll && rq.passGoal))) return;
        const Junction& jz = w.junctions[z];
        if (!w.allowed(jx, jz, e, rq.lenient)) return;
        int k = reverseEdge(w, x, e, z);
        if (k < 0) return;
        if (from != kNone) {
            uint16_t mask = w.edges[jz.firstEdge + k].turnMask;
            uint32_t outEdge = from % w.edgeCount - jx.firstEdge;
            if (mask != 0xFFFF && outEdge != i && !(outEdge < 16 && (mask >> outEdge & 1))) {
                if (rq.bannedTurnsAreHard) return;
                cost += rq.bannedTurnCost;
            }
        }
        cost += w.cost(jz, e);
        cost += rq.lengthCost * e.length;
        if (rq.streetCost > 0 && !(fast(jx) && fast(jz))) cost += uint32_t(rq.streetCost * e.length);
        if (rq.heatCost > 0 && !w.heat.empty()) cost += uint32_t(rq.heatCost * w.heat[jx.firstEdge + i]);
        uint32_t price = cost;
        if (z == rq.start && rq.firstEdge != 0xFF && k != rq.firstEdge) {
            if (!rq.firstEdgePenalty) return;
            price += rq.firstEdgePenalty;
        }
        uint32_t id = jz.firstEdge + k;
        if (rq.viaAll && rq.ordered) {                               // we search backwards, so the last place comes first
            bool any = false; float last = 0;                        // we drive from z to x
            while (passed < rq.viaAll && (rq.via[id] >> (rq.viaAll - 1 - passed) & 1)) {
                if (rq.places && (any || (passed + 1 < rq.viaAll && (rq.via[id] >> (rq.viaAll - 2 - passed) & 1)))) {
                    const float* p = rq.places[rq.viaAll - 1 - passed]; float along = 0; roadDistance(w, z, uint32_t(k), p[0], p[1], 1e9f, &along);
                    if (any && along > last + 5) break;
                    any = true; last = along;
                }
                passed++;
            }
            id += w.edgeCount * passed;
        } else if (rq.viaAll) id += w.edgeCount * (passed | rq.via[id]);
        if (seen_[id] == gen_ && (st_[id].done || st_[id].price <= price)) return;
        seen_[id] = gen_;
        st_[id] = {cost, price, from, z, false};
        push({price, id});
    }

    void build(World& w, const Request& rq, uint32_t id, Route& out) {
        out.goal = rq.goal; out.cost = st_[id].price;
        for (; id != kNone; id = st_[id].from)
            out.steps.push_back({st_[id].junction, uint8_t(id % w.edgeCount - w.junctions[st_[id].junction].firstEdge)});
    }

    void push(HeapItem v) {
        size_t i = heap_.size(); heap_.push_back(v);
        while (i) { size_t p = (i - 1) / 2; if (heap_[p].cost <= v.cost) break; heap_[i] = heap_[p]; i = p; }
        heap_[i] = v;
    }
    HeapItem pop() {
        HeapItem top = heap_[0], v = heap_.back(); heap_.pop_back();
        size_t n = heap_.size(), i = 0;
        if (n) {
            for (;;) {
                size_t c = 2 * i + 1; if (c >= n) break;
                if (c + 1 < n && heap_[c + 1].cost < heap_[c].cost) c++;
                if (heap_[c].cost >= v.cost) break;
                heap_[i] = heap_[c]; i = c;
            }
            heap_[i] = v;
        }
        return top;
    }
};

} // namespace fc
