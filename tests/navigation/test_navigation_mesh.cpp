#include "servers/navigation/navigation_mesh.h"
#include <cassert>
#include <cmath>
using namespace mex::navigation;
int main() {
    NavigationMesh mesh;
    assert(mesh.add_polygon(1, {{0,0},{2,0},{2,2},{0,2}}));
    assert(mesh.add_polygon(2, {{2,0},{4,0},{4,2},{2,2}}));
    assert(mesh.add_polygon(3, {{4,0},{6,0},{6,2},{4,2}}));
    assert(!mesh.add_polygon(4, {{0,0},{2,2},{0,2},{2,0}})); // concave/bow-tie invalid
    assert(!mesh.add_polygon(1, {{10,0},{12,0},{12,2},{10,2}}));
    assert(mesh.contains(1, {1,1}));
    assert(!mesh.contains(1, {3,1}));
    auto path = mesh.find_path({0.5f,1}, {5.5f,1});
    assert(path.found && path.polygon_ids.size() == 3 && path.points.size() == 3);
    assert(path.polygon_ids.front() == 1 && path.polygon_ids.back() == 3);
    assert(path.cost >= 5.0f);
    assert(mesh.set_polygon_enabled(2, false));
    assert(!mesh.find_path({0.5f,1}, {5.5f,1}).found);
    assert(mesh.set_polygon_enabled(2, true));
    assert(mesh.remove_polygon(2));
    assert(!mesh.find_path({0.5f,1}, {5.5f,1}).found);
    assert(mesh.find_path({0.5f,1}, {1.5f,1}).found);
    return 0;
}
