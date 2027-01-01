#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace mex::navigation {

struct Point2 {
    float x = 0.0f;
    float y = 0.0f;
    friend bool operator==(const Point2 &, const Point2 &) = default;
};

struct NavPolygon {
    std::uint32_t id = 0;
    std::vector<Point2> vertices;
    bool enabled = true;
};

struct MeshPath {
    std::vector<Point2> points;
    std::vector<std::uint32_t> polygon_ids;
    float cost = 0.0f;
    bool found = false;
};

// Navigation polygonale 2D pour surfaces convexes. Deux polygones sont voisins
// lorsqu'ils partagent une arête (dans la tolérance configurée).
class NavigationMesh final {
public:
    explicit NavigationMesh(float edge_tolerance = 1e-4f);
    bool add_polygon(std::uint32_t id, std::vector<Point2> vertices);
    bool remove_polygon(std::uint32_t id);
    bool set_polygon_enabled(std::uint32_t id, bool enabled);
    bool contains(std::uint32_t id, Point2 point) const noexcept;
    std::size_t polygon_count() const noexcept { return polygons.size(); }
    MeshPath find_path(Point2 start, Point2 goal) const;

private:
    struct PolygonData { NavPolygon polygon; Point2 center; float area = 0.0f; };
    const PolygonData *find_polygon(std::uint32_t id) const noexcept;
    static bool valid_convex_polygon(const std::vector<Point2> &vertices) noexcept;
    static Point2 centroid(const std::vector<Point2> &vertices) noexcept;
    static float distance(Point2 a, Point2 b) noexcept;
    bool share_edge(const NavPolygon &a, const NavPolygon &b) const noexcept;
    float tolerance;
    std::vector<PolygonData> polygons;
};

} // namespace mex::navigation
