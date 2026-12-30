// Search along the route: how far a place is from the route line, and between which stops it costs the least extra driving.
// No game or Windows in here, test/test_router.cpp uses it too. Included after router.h.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

struct Beside { float off, along; };              // metres beside the line; metres along it to there
class RouteLine {
    struct Part { size_t from, to; float x0, y0, x1, y1; };      // a piece of the line and the box around it, so that most of it can be left out
    std::vector<Dir> p; std::vector<float> at; std::vector<Part> parts;
public:
    explicit RouteLine(std::vector<Dir> points) : p(std::move(points)), at(p.size(), 0.f) {
        for (size_t i = 1; i < p.size(); i++) at[i] = at[i - 1] + std::hypot(p[i].x - p[i - 1].x, p[i].y - p[i - 1].y);
        for (size_t i = 0; i + 1 < p.size(); i += 48) {
            Part q{i, std::min(i + 48, p.size() - 1), 1e9f, 1e9f, -1e9f, -1e9f};
            for (size_t k = q.from; k <= q.to; k++) { q.x0 = std::fmin(q.x0, p[k].x); q.y0 = std::fmin(q.y0, p[k].y); q.x1 = std::fmax(q.x1, p[k].x); q.y1 = std::fmax(q.y1, p[k].y); }
            parts.push_back(q);
        }
    }
    float length() const { return at.empty() ? 0 : at.back(); }
    // Of two spots about as near, the first one. `after`: only from there on.
    Beside beside(float x, float y, float after = -1) const {
        Beside b{1e9f, 0};
        for (const Part& q : parts) {
            const float dx = std::fmax(0.f, std::fmax(q.x0 - x, x - q.x1)), dy = std::fmax(0.f, std::fmax(q.y0 - y, y - q.y1)); if (at[q.to] < after || std::hypot(dx, dy) >= b.off) continue;
            for (size_t i = q.from; i < q.to; i++) {
                if (at[i + 1] < after) continue;
                const float vx = p[i + 1].x - p[i].x, vy = p[i + 1].y - p[i].y, n = vx * vx + vy * vy; float t = n > 0 ? ((x - p[i].x) * vx + (y - p[i].y) * vy) / n : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
                const float d = std::hypot(p[i].x + t * vx - x, p[i].y + t * vy - y), s = at[i] + t * (at[i + 1] - at[i]); if (s >= after && d < b.off - (s > b.along + 100 ? 20 : 0)) b = {d, s};
            }
        }
        return b;
    }
    // Before which of the places of the route (in driving order, the end last) a place at `along` comes.
    size_t turnOf(float along, const std::vector<Dir>& route) const {
        float s = 0; size_t i = 0;
        for (; i + 1 < route.size(); i++) { const Beside b = beside(route[i].x, route[i].y, s); if (b.off > 300) break; s = b.along; if (s > along) return i; }      // too far from the line: that is not drawn so far
        return i;
    }
};
// d: metres by road between all of these: the player, the places of the route (the end last), and the ones to choose from.
struct Detour { int which; size_t before; float extra; };
inline Detour leastDetour(const std::vector<std::vector<float>>& d, size_t route) {
    Detour best{-1, 0, 5e5f}; if (!route) return best;
    for (size_t c = route + 1; c < d.size(); c++) for (size_t i = 0; i < route; i++) { const float e = d[i][c] + d[c][i + 1] - d[i][i + 1]; if (e < best.extra - 1) best = {int(c - route - 1), i, e}; }
    return best;
}
