#include "navigation_agent.h"

#include <algorithm>
#include <cmath>

namespace mex::navigation {
namespace {
float length(Point2 p) noexcept { return std::hypot(p.x, p.y); }
Point2 subtract(Point2 a, Point2 b) noexcept { return {a.x - b.x, a.y - b.y}; }
}

NavigationAgent2D::NavigationAgent2D(float speed_value, float tolerance_value) {
    set_speed(speed_value);
    set_target_tolerance(tolerance_value);
}

void NavigationAgent2D::set_position(Point2 p) noexcept {
    if (std::isfinite(p.x) && std::isfinite(p.y)) current_position = p;
}

void NavigationAgent2D::set_speed(float value) noexcept {
    if (std::isfinite(value)) movement_speed = std::max(0.0f, value);
}

void NavigationAgent2D::set_target_tolerance(float value) noexcept {
    if (std::isfinite(value)) arrival_tolerance = std::max(0.0f, value);
}

void NavigationAgent2D::set_path(const MeshPath &path) {
    waypoints = path.found ? path.points : std::vector<Point2>{};
    waypoint_index = 0;
    while (waypoint_index < waypoints.size() && length(subtract(waypoints[waypoint_index], current_position)) <= arrival_tolerance) ++waypoint_index;
}

void NavigationAgent2D::clear_path() noexcept {
    waypoints.clear();
    waypoint_index = 0;
}

std::size_t NavigationAgent2D::remaining_waypoints() const noexcept {
    return waypoint_index < waypoints.size() ? waypoints.size() - waypoint_index : 0;
}

Point2 NavigationAgent2D::desired_velocity() const noexcept {
    if (!has_path() || movement_speed <= 0.0f) return {};
    const Point2 direction = subtract(waypoints[waypoint_index], current_position);
    const float distance = length(direction);
    if (distance <= arrival_tolerance || distance <= 1e-7f) return {};
    const float scale = movement_speed / distance;
    return {direction.x * scale, direction.y * scale};
}

bool NavigationAgent2D::step(float delta) noexcept {
    if (!std::isfinite(delta) || delta <= 0.0f || !has_path() || movement_speed <= 0.0f) return false;
    const float max_distance = movement_speed * delta;
    bool moved = false;
    float remaining = max_distance;
    while (has_path() && remaining > 0.0f) {
        const Point2 direction = subtract(waypoints[waypoint_index], current_position);
        const float distance = length(direction);
        if (distance <= arrival_tolerance || distance <= 1e-7f) {
            current_position = waypoints[waypoint_index++];
            continue;
        }
        if (distance <= remaining) {
            current_position = waypoints[waypoint_index++];
            remaining -= distance;
            moved = true;
        } else {
            const float scale = remaining / distance;
            current_position.x += direction.x * scale;
            current_position.y += direction.y * scale;
            moved = true;
            remaining = 0.0f;
        }
    }
    return moved;
}

} // namespace mex::navigation
