#include "navigation_mesh.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>

namespace mex::navigation {
namespace {
float cross(Point2 a, Point2 b, Point2 c) noexcept {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}
bool near(Point2 a, Point2 b, float epsilon) noexcept {
    return std::fabs(a.x - b.x) <= epsilon && std::fabs(a.y - b.y) <= epsilon;
}
}

NavigationMesh::NavigationMesh(float edge_tolerance) : tolerance(std::isfinite(edge_tolerance) ? std::max(edge_tolerance, 1e-7f) : 1e-4f) {}

bool NavigationMesh::valid_convex_polygon(const std::vector<Point2> &v) noexcept {
    if (v.size() < 3) return false;
    float sign = 0.0f;
    double twice_area = 0.0;
    for (std::size_t i = 0; i < v.size(); ++i) {
        const Point2 a = v[i], b = v[(i + 1) % v.size()], c = v[(i + 2) % v.size()];
        if (!std::isfinite(a.x) || !std::isfinite(a.y)) return false;
        twice_area += static_cast<double>(a.x) * b.y - static_cast<double>(b.x) * a.y;
        const float turn = cross(a, b, c);
        if (std::fabs(turn) <= 1e-7f) continue;
        if (sign == 0.0f) sign = turn;
        else if ((sign > 0.0f) != (turn > 0.0f)) return false;
    }
    return sign != 0.0f && std::fabs(twice_area) > 1e-7;
}

Point2 NavigationMesh::centroid(const std::vector<Point2> &v) noexcept {
    double area2 = 0.0, x = 0.0, y = 0.0;
    for (std::size_t i = 0; i < v.size(); ++i) {
        const Point2 a = v[i], b = v[(i + 1) % v.size()];
        const double c = static_cast<double>(a.x) * b.y - static_cast<double>(b.x) * a.y;
        area2 += c;
        x += (a.x + b.x) * c;
        y += (a.y + b.y) * c;
    }
    if (std::fabs(area2) < 1e-10) {
        Point2 result{};
        for (Point2 p : v) { result.x += p.x; result.y += p.y; }
        result.x /= static_cast<float>(v.size()); result.y /= static_cast<float>(v.size());
        return result;
    }
    const double factor = 1.0 / (3.0 * area2);
    return {static_cast<float>(x * factor), static_cast<float>(y * factor)};
}

float NavigationMesh::distance(Point2 a, Point2 b) noexcept {
    return std::hypot(a.x - b.x, a.y - b.y);
}

const NavigationMesh::PolygonData *NavigationMesh::find_polygon(std::uint32_t id) const noexcept {
    const auto it = std::find_if(polygons.begin(), polygons.end(), [id](const PolygonData &p) { return p.polygon.id == id; });
    return it == polygons.end() ? nullptr : &*it;
}

bool NavigationMesh::add_polygon(std::uint32_t id, std::vector<Point2> vertices) {
    if (find_polygon(id) || !valid_convex_polygon(vertices)) return false;
    polygons.push_back({NavPolygon{id, std::move(vertices), true}, {}, 0.0f});
    polygons.back().center = centroid(polygons.back().polygon.vertices);
    return true;
}

bool NavigationMesh::remove_polygon(std::uint32_t id) {
    const auto it = std::find_if(polygons.begin(), polygons.end(), [id](const PolygonData &p) { return p.polygon.id == id; });
    if (it == polygons.end()) return false;
    polygons.erase(it);
    return true;
}

bool NavigationMesh::set_polygon_enabled(std::uint32_t id, bool enabled) {
    auto it = std::find_if(polygons.begin(), polygons.end(), [id](const PolygonData &p) { return p.polygon.id == id; });
    if (it == polygons.end()) return false;
    it->polygon.enabled = enabled;
    return true;
}

bool NavigationMesh::contains(std::uint32_t id, Point2 p) const noexcept {
    const PolygonData *data = find_polygon(id);
    if (!data || !data->polygon.enabled || !std::isfinite(p.x) || !std::isfinite(p.y)) return false;
    const auto &v = data->polygon.vertices;
    float sign = 0.0f;
    for (std::size_t i = 0; i < v.size(); ++i) {
        const float c = cross(v[i], v[(i + 1) % v.size()], p);
        if (std::fabs(c) <= tolerance) continue;
        if (sign == 0.0f) sign = c;
        else if ((sign > 0.0f) != (c > 0.0f)) return false;
    }
    return true;
}

bool NavigationMesh::share_edge(const NavPolygon &a, const NavPolygon &b) const noexcept {
    for (std::size_t i = 0; i < a.vertices.size(); ++i) {
        const Point2 a0 = a.vertices[i], a1 = a.vertices[(i + 1) % a.vertices.size()];
        for (std::size_t j = 0; j < b.vertices.size(); ++j) {
            const Point2 b0 = b.vertices[j], b1 = b.vertices[(j + 1) % b.vertices.size()];
            if ((near(a0, b1, tolerance) && near(a1, b0, tolerance)) || (near(a0, b0, tolerance) && near(a1, b1, tolerance))) return true;
        }
    }
    return false;
}

MeshPath NavigationMesh::find_path(Point2 start, Point2 goal) const {
    MeshPath result;
    if (!std::isfinite(start.x) || !std::isfinite(start.y) || !std::isfinite(goal.x) || !std::isfinite(goal.y)) return result;
    const std::size_t count = polygons.size();
    const auto locate = [&](Point2 p) -> int {
        for (std::size_t i = 0; i < count; ++i) if (contains(polygons[i].polygon.id, p)) return static_cast<int>(i);
        return -1;
    };
    const int source = locate(start), target = locate(goal);
    if (source < 0 || target < 0) return result;
    if (source == target) { result.points = {start, goal}; result.polygon_ids = {polygons[source].polygon.id}; result.found = true; result.cost = distance(start, goal); return result; }

    struct Entry { int index; float score; };
    struct Greater { bool operator()(const Entry &a, const Entry &b) const { return a.score > b.score; } };
    const float infinity = std::numeric_limits<float>::infinity();
    std::vector<float> costs(count, infinity);
    std::vector<int> parents(count, -1);
    std::vector<bool> closed(count, false);
    std::priority_queue<Entry, std::vector<Entry>, Greater> open;
    costs[static_cast<std::size_t>(source)] = 0.0f;
    open.push({source, distance(polygons[source].center, polygons[target].center)});
    while (!open.empty()) {
        const int current = open.top().index; open.pop();
        if (closed[static_cast<std::size_t>(current)]) continue;
        closed[static_cast<std::size_t>(current)] = true;
        if (current == target) break;
        for (std::size_t next = 0; next < count; ++next) {
            if (closed[next] || !polygons[next].polygon.enabled || static_cast<int>(next) == current) continue;
            if (!share_edge(polygons[current].polygon, polygons[next].polygon)) continue;
            const float candidate = costs[static_cast<std::size_t>(current)] + distance(polygons[current].center, polygons[next].center);
            if (candidate < costs[next]) {
                costs[next] = candidate;
                parents[next] = current;
                open.push({static_cast<int>(next), candidate + distance(polygons[next].center, polygons[target].center)});
            }
        }
    }
    if (!closed[static_cast<std::size_t>(target)]) return result;
    std::vector<int> route;
    for (int at = target; at >= 0; at = parents[static_cast<std::size_t>(at)]) route.push_back(at);
    std::reverse(route.begin(), route.end());
    result.points.push_back(start);
    for (std::size_t i = 1; i + 1 < route.size(); ++i) result.points.push_back(polygons[static_cast<std::size_t>(route[i])].center);
    result.points.push_back(goal);
    for (int index : route) result.polygon_ids.push_back(polygons[static_cast<std::size_t>(index)].polygon.id);
    result.cost = distance(start, polygons[static_cast<std::size_t>(route.front())].center) + costs[static_cast<std::size_t>(target)] + distance(polygons[static_cast<std::size_t>(route.back())].center, goal);
    result.found = true;
    return result;
}

} // namespace mex::navigation
