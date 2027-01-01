#include "scene/animation/animation_pose_graph.h"
#include "scene/3d/skeleton_3d.h"
#include <cmath>
#include <functional>
#include <set>

namespace mex {
bool AnimationPoseGraph::set_data(const Dictionary &data) {
    std::map<int,Node> next;
    Array list=data.get(Variant("nodes"),Variant(Array())).as_array();
    for (const Variant &v:list.vec()) {
        Dictionary d=v.as_dictionary(); Node n;
        n.id=(int)d.get(Variant("id"),Variant(-1)).as_int();
        n.type=(int)d.get(Variant("type"),Variant(Clip)).as_int();
        n.a=(int)d.get(Variant("a"),Variant(-1)).as_int();
        n.b=(int)d.get(Variant("b"),Variant(-1)).as_int();
        n.clip=d.get(Variant("clip"),Variant(String())).as_string();
        n.parameter=d.get(Variant("parameter"),Variant(String())).as_string();
        n.weight=(real_t)d.get(Variant("weight"),Variant(.5f)).as_float();
        n.position=d.get(Variant("position"),Variant(Vector2())).as_vector2();
        if (n.id<0 || n.type<Clip || n.type>Output || next.count(n.id) || !std::isfinite(n.weight)) return false;
        next[n.id]=n;
    }
    int result=(int)data.get(Variant("output"),Variant(-1)).as_int();
    if (result!=-1 && !next.count(result)) return false;
    std::set<int> visiting,done;
    std::function<bool(int)> valid=[&](int id) {
        if (id==-1 || done.count(id)) return true;
        auto it=next.find(id);
        if (it==next.end() || visiting.count(id)) return false;
        visiting.insert(id);
                int type=it->second.type;
        if (type!=Clip && !valid(it->second.a)) return false;
        if ((type==Blend || type==Add || type==Transition) && !valid(it->second.b)) return false;
        visiting.erase(id); done.insert(id); return true;
    };
    for (const auto &entry:next) if (!valid(entry.first)) return false;
    nodes=std::move(next); output=result; return true;
}
Dictionary AnimationPoseGraph::get_data() const {
    Dictionary data; Array list;
    for (const auto &entry:nodes) {
        const Node &n=entry.second; Dictionary d;
        d[Variant("id")]=Variant(n.id); d[Variant("type")]=Variant(n.type);
        d[Variant("a")]=Variant(n.a); d[Variant("b")]=Variant(n.b);
        d[Variant("clip")]=Variant(n.clip); d[Variant("parameter")]=Variant(n.parameter);
        d[Variant("weight")]=Variant(n.weight); d[Variant("position")]=Variant(n.position);
        list.push_back(Variant(d));
    }
    data[Variant("nodes")]=Variant(list); data[Variant("output")]=Variant(output); return data;
}
bool AnimationPoseGraph::evaluate(Skeleton3D &s,double time,const std::map<String,real_t> &parameters,AnimationPose &out) const {
    if (!std::isfinite(time) || !nodes.count(output)) return false;
    using Key=std::pair<int,double>;
    std::map<Key,AnimationPose> cache;
    std::function<bool(int,double)> eval=[&](int id,double at) {
        if (!std::isfinite(at)) return false;
        Key key{id,at};
        if (cache.count(key)) return true;
        auto it=nodes.find(id); if (it==nodes.end()) return false;
        const Node &n=it->second; AnimationPose pose;
        real_t weight=n.weight;
        auto p=parameters.find(n.parameter);
        if (!n.parameter.empty() && p!=parameters.end()) weight=p->second;
        if (!std::isfinite(weight)) return false;
        if (n.type==Clip) {
            real_t length=s.get_animation_length(n.clip);
            if (length<=0 || !s.sample_animation_pose(n.clip,std::fmod(std::max(0.0,at),(double)length),pose)) return false;
        } else if (n.type==TimeScale || n.type==Output) {
            double input_time=n.type==TimeScale?at*weight:at;
            if (!eval(n.a,input_time)) return false;
            pose=cache.at({n.a,input_time});
        } else {
            if (!eval(n.a,at)||!eval(n.b,at)) return false;
            AnimationPoseLayer layer; layer.pose=cache.at({n.b,at}); layer.weight=weight;
            layer.mode=n.type==Add?AnimationLayerMode::Additive:AnimationLayerMode::Override;
            if (!AnimationMixer::mix(cache.at({n.a,at}),s.get_rest_pose(),{layer},pose)) return false;
        }
        cache[key]=std::move(pose); return true;
    };
    if (!eval(output,time)) return false;
    out=std::move(cache.at({output,time})); return true;
}
}

