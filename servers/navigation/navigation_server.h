#pragma once
#include <cstdint>
#include <vector>
namespace mex::navigation {
struct GridPoint { int x=0; int y=0; friend bool operator==(const GridPoint&,const GridPoint&)=default; };
struct NavigationPath { std::vector<GridPoint> points; float cost=0.0f; bool found=false; };
// Deterministic 4/8-neighbour grid navigation. Coordinates are integer cell coordinates.
class NavigationServer final {
public:
    NavigationServer(int width, int height);
    bool set_walkable(GridPoint cell, bool walkable);
    bool is_walkable(GridPoint cell) const noexcept;
    NavigationPath find_path(GridPoint start, GridPoint goal, bool allow_diagonal=true) const;
    int width() const noexcept { return width_; }
    int height() const noexcept { return height_; }
private:
    int index(GridPoint p) const noexcept { return p.y*width_+p.x; }
    bool inside(GridPoint p) const noexcept;
    int width_,height_;
    std::vector<std::uint8_t> walkable_;
};
}
