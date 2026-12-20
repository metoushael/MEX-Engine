#include "servers/navigation/navigation_server.h"
#include <cassert>
int main(){mex::navigation::NavigationServer nav(8,8);for(int y=0;y<7;++y)nav.set_walkable({3,y},false);auto p=nav.find_path({0,0},{7,7});assert(p.found&&!p.points.empty());nav.set_walkable({7,7},false);assert(!nav.find_path({0,0},{7,7}).found);}
