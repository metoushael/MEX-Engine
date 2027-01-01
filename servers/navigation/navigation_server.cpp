#include "servers/navigation/navigation_server.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
namespace mex::navigation {
NavigationServer::NavigationServer(int w,int h):width_(w),height_(h),walkable_(static_cast<std::size_t>(w>0&&h>0?w*h:0),1) { if(w<=0||h<=0){width_=height_=0;} }
bool NavigationServer::inside(GridPoint p) const noexcept{return p.x>=0&&p.y>=0&&p.x<width_&&p.y<height_;}
bool NavigationServer::set_walkable(GridPoint p,bool v){if(!inside(p))return false;walkable_[index(p)]=v?1:0;return true;}
bool NavigationServer::is_walkable(GridPoint p) const noexcept{return inside(p)&&walkable_[index(p)]!=0;}
NavigationPath NavigationServer::find_path(GridPoint start,GridPoint goal,bool diagonal) const {
    NavigationPath result; if(!is_walkable(start)||!is_walkable(goal))return result; if(start==goal){result.points.push_back(start);result.found=true;return result;}
    struct Node{int id;float f;}; struct Greater{bool operator()(const Node&a,const Node&b)const{return a.f>b.f;}};
    const int count=width_*height_; const float inf=std::numeric_limits<float>::infinity();
    std::vector<float> g(count,inf); std::vector<int> parent(count,-1); std::vector<std::uint8_t> closed(count,0);
    auto heuristic=[&](GridPoint p){int dx=std::abs(p.x-goal.x),dy=std::abs(p.y-goal.y);return diagonal?static_cast<float>(std::max(dx,dy)+(1.41421356-1.0)*std::min(dx,dy)):static_cast<float>(dx+dy);};
    std::priority_queue<Node,std::vector<Node>,Greater> open; const int sid=index(start),gid=index(goal);g[sid]=0;open.push({sid,heuristic(start)});
    const int dxs[8]={1,-1,0,0,1,1,-1,-1},dys[8]={0,0,1,-1,1,-1,1,-1};
    while(!open.empty()) {int id=open.top().id;open.pop();if(closed[id])continue;closed[id]=1;if(id==gid)break;GridPoint p{id%width_,id/width_};
      for(int k=0;k<(diagonal?8:4);++k){GridPoint q{p.x+dxs[k],p.y+dys[k]};if(!is_walkable(q))continue;const bool diag=dxs[k]!=0&&dys[k]!=0;if(diag&&(!is_walkable({p.x+dxs[k],p.y})||!is_walkable({p.x,p.y+dys[k]})))continue;int qi=index(q);float ng=g[id]+(diag?1.41421356f:1.0f);if(ng<g[qi]){g[qi]=ng;parent[qi]=id;open.push({qi,ng+heuristic(q)});}}
    }
    if (!closed[gid]) return result;
    for (int id = gid; id != -1; id = parent[id]) result.points.push_back({id % width_, id / width_});
    std::reverse(result.points.begin(), result.points.end());
    result.cost = g[gid];
    result.found = true;
    return result;
}
}
