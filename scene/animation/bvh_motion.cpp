#include "scene/animation/bvh_motion.h"
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <limits>
#include <set>

namespace mex {
namespace {
struct Reader {
    std::istream &in;
    BVHMotion motion;
    struct Channel { int bone, axis; bool rotation; };
    std::vector<Channel> channels;
    std::set<String> names;
    String problem;
    bool token(String &s) {
        s.clear();
        in >> std::ws;
        int c=in.peek();
        if (c==EOF) return false;
        if (c=='{' || c=='}') { s+=(char)in.get(); return true; }
        while ((c=in.peek())!=EOF && !std::isspace((unsigned char)c) && c!='{' && c!='}') {
            if (s.size()>1024) return false;
            s+=(char)in.get();
        }
        return !s.empty();
    }
    bool expect(const String &wanted) {
        String s;
        if (token(s) && s==wanted) return true;
        problem="Element attendu : "+wanted; return false;
    }
    bool number(double &v) {
        String s; if (!token(s)) return false;
        char *end=nullptr; v=std::strtod(s.c_str(),&end);
        return end==s.c_str()+s.size() && std::isfinite(v);
    }
    bool integer(int &v,int max) {
        double d; if (!number(d) || d<0 || d>max || std::floor(d)!=d) return false;
        v=(int)d; return true;
    }
    bool label(const String &word) {
        String s; if (!token(s)) return false;
        if (s==word+":") return true;
        return s==word && expect(":");
    }
    bool joint(int parent,int depth,float scale) {
        String name;
        if (depth>256 || motion.bones.size()>=4096 || !token(name) || name.empty() || !names.insert(name).second) return false;
        int id=(int)motion.bones.size(); GLTFData::Bone bone; bone.name=name; bone.parent=parent;
        motion.bones.push_back(bone);
        if (!expect("{") || !expect("OFFSET")) return false;
        double x,y,z;
        if (!number(x)||!number(y)||!number(z)) return false;
        motion.bones[id].position=Vector3(x*scale,y*scale,z*scale);
        if (!expect("CHANNELS")) return false;
        int count; if (!integer(count,6)) return false;
        bool used[6]={};
        for (int i=0;i<count;++i) {
            String c; if (!token(c)) return false;
            int axis=c.size()? (c[0]=='X'?0:c[0]=='Y'?1:c[0]=='Z'?2:-1):-1;
            bool rot=c.size()>1 && c.substr(1)=="rotation";
            if (axis<0 || (!rot && c.substr(1)!="position") || used[axis+(rot?3:0)]) return false;
            used[axis+(rot?3:0)]=true; channels.push_back({id,axis,rot});
        }
        String word;
        while (token(word)) {
            if (word=="}") return true;
            if (word=="JOINT") { if (!joint(id,depth+1,scale)) return false; }
            else if (word=="End") {
                if (!expect("Site") || !expect("{") || !expect("OFFSET") ||
                    !number(x)||!number(y)||!number(z)||!expect("}")) return false;
            } else return false;
        }
        return false;
    }
};
}
bool read_bvh(std::istream &input,const String &name,float scale,BVHMotion &out,String &error) {
    error.clear();
    if (name.empty() || !std::isfinite(scale) || scale<=0) { error="Nom ou echelle invalide."; return false; }
    Reader r{input};
    if (!r.expect("HIERARCHY") || !r.expect("ROOT") || !r.joint(-1,0,scale) ||
        !r.expect("MOTION") || !r.label("Frames")) {
        error=r.problem.empty()?"Hierarchie BVH invalide.":r.problem; return false;
    }
    int frames; double dt;
    if (!r.integer(frames,1000000) || frames<1 || !r.expect("Frame") || !r.label("Time") ||
        !r.number(dt) || dt<=0 || !std::isfinite(dt*frames) ||
        r.channels.empty() || (size_t)frames>12000000/r.channels.size()) {
        error="Duree ou nombre de frames invalide."; return false;
    }
    auto &m=r.motion; m.frame_count=frames; m.frame_time=dt; m.clip.name=name;
    m.clip.length=(float)(dt*frames);
    if (!std::isfinite(m.clip.length) || m.clip.length<=0) { error="Duree invalide."; return false; }
    std::vector<GLTFData::Track> pos(m.bones.size()), rot(m.bones.size());
    for (size_t i=0;i<m.bones.size();++i) {
        pos[i].bone=rot[i].bone=(int)i; pos[i].path=0; rot[i].path=1;
    }
    for (int f=0;f<frames;++f) {
        std::vector<Vector3> p; std::vector<Quaternion> q(m.bones.size());
        for (const auto &b:m.bones) p.push_back(b.position);
        for (const auto &c:r.channels) {
            double value; if (!r.number(value) || std::abs(value)>1e12) { error="Frame BVH incomplete ou invalide."; return false; }
            if (c.rotation) {
                Vector3 axis; axis[c.axis]=1;
                q[c.bone]=q[c.bone]*Quaternion(axis,(real_t)(value*0.017453292519943295));
            } else p[c.bone][c.axis]+=(real_t)(value*scale);
        }
        float t=(float)(f*dt);
        for (size_t i=0;i<m.bones.size();++i) {
            auto &a=pos[i]; auto &b=rot[i]; a.times.push_back(t); b.times.push_back(t);
            a.values.insert(a.values.end(),{p[i].x,p[i].y,p[i].z});
            Quaternion v=q[i].normalized(); b.values.insert(b.values.end(),{v.x,v.y,v.z,v.w});
        }
    }
    String extra; if (r.token(extra)) { error="Donnees supplementaires apres les frames."; return false; }
    for (size_t i=0;i<m.bones.size();++i) {
        m.clip.tracks.push_back(std::move(pos[i])); m.clip.tracks.push_back(std::move(rot[i]));
    }
    out=std::move(m); return true;
}
void bvh_native_data(const BVHMotion &m,Array &rig,Dictionary &clips) {
    rig=Array(); clips=Dictionary();
    for (const auto &b:m.bones) {
        Dictionary d; d[Variant("name")]=Variant(b.name); d[Variant("parent")]=Variant(b.parent);
        d[Variant("position")]=Variant(b.position); d[Variant("rotation")]=Variant(b.rotation.get_euler());
        d[Variant("scale")]=Variant(b.scale); rig.push_back(Variant(d));
    }
    Dictionary clip; clip[Variant("length")]=Variant(m.clip.length); Array tracks;
    for (const auto &t:m.clip.tracks) {
        Dictionary d; Array times,values;
        for (float v:t.times) times.push_back(Variant(v));
        for (float v:t.values) values.push_back(Variant(v));
        d[Variant("bone")]=Variant(t.bone); d[Variant("path")]=Variant(t.path);
        d[Variant("times")]=Variant(times); d[Variant("values")]=Variant(values); tracks.push_back(Variant(d));
    }
    clip[Variant("tracks")]=Variant(tracks); clips[Variant(m.clip.name)]=Variant(clip);
}
}
