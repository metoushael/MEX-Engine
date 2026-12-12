#pragma once

#include "servers/navigation/navigation_mesh.h"

#include <cstddef>
#include <vector>

namespace mex::navigation {

// Agent de déplacement 2D : suit un chemin calculé par NavigationMesh.
// step() est déterministe et ne dépend d'aucun moteur physique externe.
class NavigationAgent2D final {
public:
    explicit NavigationAgent2D(float speed = 4.0f, float target_tolerance = 0.05f);
    void set_position(Point2 position) noexcept;
    Point2 position() const noexcept { return current_position; }
    void set_speed(float speed) noexcept;
    float speed() const noexcept { return movement_speed; }
    void set_target_tolerance(float tolerance) noexcept;
    float target_tolerance() const noexcept { return arrival_tolerance; }
    void set_path(const MeshPath &path);
    void clear_path() noexcept;
    bool has_path() const noexcept { return waypoint_index < waypoints.size(); }
    bool is_navigation_finished() const noexcept { return !has_path(); }
    std::size_t remaining_waypoints() const noexcept;
    Point2 desired_velocity() const noexcept;
    bool step(float delta_seconds) noexcept;

private:
    Point2 current_position{};
    std::vector<Point2> waypoints;
    std::size_t waypoint_index = 0;
    float movement_speed = 4.0f;
    float arrival_tolerance = 0.05f;
};

} // namespace mex::navigation
