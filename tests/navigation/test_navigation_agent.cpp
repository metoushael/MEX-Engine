#include "servers/navigation/navigation_agent.h"
#include <cassert>
#include <cmath>
using namespace mex::navigation;
int main() {
    NavigationAgent2D agent(2.0f, 0.01f);
    agent.set_position({0, 0});
    MeshPath path; path.found = true; path.points = {{0,0},{1,0},{1,1}};
    agent.set_path(path);
    assert(agent.has_path());
    auto velocity = agent.desired_velocity();
    assert(std::fabs(velocity.x - 2.0f) < 1e-5f && std::fabs(velocity.y) < 1e-5f);
    assert(agent.step(0.25f));
    assert(std::fabs(agent.position().x - 0.5f) < 1e-5f);
    assert(agent.step(0.5f)); // atteint (1,0), puis avance vers (1,1)
    assert(std::fabs(agent.position().x - 1.0f) < 1e-5f);
    assert(std::fabs(agent.position().y - 0.5f) < 1e-5f);
    assert(agent.step(0.25f));
    assert(agent.is_navigation_finished());
    assert(std::fabs(agent.position().y - 1.0f) < 1e-5f);
    assert(!agent.step(0.1f));
    return 0;
}
