#include "scene/3d/deformable_body_3d.h"
#include "scene/main/scene_tree.h"
#include <algorithm>
#include <cmath>

void DeformableBody3D::rebuild() {
    solver.clear();edges.clear();
    int h=mode==0?1:height, d=mode==2?depth:1;
    auto index=[&](int x,int y,int z){return (size_t)((z*h+y)*width+x);};
    for(int z=0;z<d;++z) for(int y=0;y<h;++y) for(int x=0;x<width;++x) {
        Vector3 p=mode==0?Vector3(0,-x*spacing,0):Vector3(x*spacing,-y*spacing,z*spacing);
        bool pinned=pin_top && (mode==0?x==0:y==0);
        solver.add_particle(p,pinned?0:1);
    }
    auto link=[&](size_t a,size_t b,real_t c) {
        if(solver.add_distance(a,b,c)) edges.emplace_back(a,b);
    };
    for(int z=0;z<d;++z) for(int y=0;y<h;++y) for(int x=0;x<width;++x) {
        size_t a=index(x,y,z);
        if(x+1<width) link(a,index(x+1,y,z),compliance);
        if(y+1<h) link(a,index(x,y+1,z),compliance);
        if(z+1<d) link(a,index(x,y,z+1),compliance);
        if(y+1<h && x+1<width) {
            link(a,index(x+1,y+1,z),compliance);
            link(index(x+1,y,z),index(x,y+1,z),compliance);
        }
        if(x+2<width) link(a,index(x+2,y,z),compliance+1e-4f);
        if(y+2<h) link(a,index(x,y+2,z),compliance+1e-4f);
    }
}
void DeformableBody3D::set_mode(int v) { if(v>=0&&v<=2) {mode=v;rebuild();} }
void DeformableBody3D::set_width(int v) { width=std::clamp(v,2,32);rebuild(); }
void DeformableBody3D::set_height(int v) { height=std::clamp(v,2,32);rebuild(); }
void DeformableBody3D::set_depth(int v) { depth=std::clamp(v,2,8);rebuild(); }
void DeformableBody3D::set_spacing(real_t v) { if(std::isfinite(v)&&v>0) {spacing=v;rebuild();} }
void DeformableBody3D::set_compliance(real_t v) { if(std::isfinite(v)&&v>=0) {compliance=v;rebuild();} }
void DeformableBody3D::set_pin_top(bool v) { pin_top=v;rebuild(); }
void DeformableBody3D::set_floor_height(real_t v) { if(std::isfinite(v)) floor_height=v; }
void DeformableBody3D::_notification(int what) {
    if(what==NOTIFICATION_ENTER_TREE) {
        if(solver.particles().empty()) rebuild();
        set_physics_process_internal(!get_tree()->is_edit_mode());
    } else if(what==NOTIFICATION_EXIT_TREE) set_physics_process_internal(false);
    else if(what==NOTIFICATION_INTERNAL_PHYSICS_PROCESS && enabled) {
        solver.set_floor(floor_enabled,floor_height);
        solver.step((real_t)get_physics_process_delta_time(),gravity);
    }
}
Array DeformableBody3D::get_particle_positions() const {
    Array a;for(const auto &p:solver.particles()) a.push_back(Variant(p.position));return a;
}
void DeformableBody3D::_edit_get_gizmo_lines(std::vector<RenderingServer3D::Line> *lines) const {
    const auto &p=solver.particles();const auto t=get_global_transform();
    for(const auto &e:edges) lines->push_back({t.xform(p[e.first].position),t.xform(p[e.second].position),Color(.2f,.8f,1,1)});
}
void DeformableBody3D::_bind_methods() {
#define BIND_SETTING(setter,getter,label,type) \
    ClassDB::bind_method(D_METHOD(#setter,"value"), &DeformableBody3D::setter); \
    ClassDB::bind_method(D_METHOD(#getter), &DeformableBody3D::getter); \
    ADD_PROPERTY(PropertyInfo(Variant::type,label),#setter,#getter)
    BIND_SETTING(set_mode,get_mode,"mode",INT);
    BIND_SETTING(set_width,get_width,"width",INT);
    BIND_SETTING(set_height,get_height,"height",INT);
    BIND_SETTING(set_depth,get_depth,"depth",INT);
    BIND_SETTING(set_spacing,get_spacing,"spacing",FLOAT);
    BIND_SETTING(set_compliance,get_compliance,"compliance",FLOAT);
    BIND_SETTING(set_pin_top,is_pin_top,"pin_top",BOOL);
    BIND_SETTING(set_enabled,is_enabled,"enabled",BOOL);
    BIND_SETTING(set_gravity,get_gravity,"gravity",VECTOR3);
    BIND_SETTING(set_floor_enabled,is_floor_enabled,"floor_enabled",BOOL);
    BIND_SETTING(set_floor_height,get_floor_height,"floor_height",FLOAT);
#undef BIND_SETTING
    ClassDB::bind_method(D_METHOD("reset_simulation"), &DeformableBody3D::reset_simulation);
    ClassDB::bind_method(D_METHOD("get_particle_positions"), &DeformableBody3D::get_particle_positions);
}
