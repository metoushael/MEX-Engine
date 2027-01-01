#include "scene/animation/animation_compression.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
namespace mex {
static bool finite_vec(const Vector3 &v) { return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z); }
bool CompressedPoseSequence::encode(const std::vector<AnimationPose> &frames) {
    if(frames.empty()||frames.front().bones.empty()) return false;
    size_t n=frames.front().bones.size();
    std::vector<Range> rs(n);
    for(size_t i=0;i<n;++i) {
        rs[i]={frames[0].bones[i].position,frames[0].bones[i].position,frames[0].bones[i].scale,frames[0].bones[i].scale};
    }
    for(const auto &f:frames) {
        if(f.bones.size()!=n) return false;
        for(size_t i=0;i<n;++i) {
            const auto &b=f.bones[i];
            if(!finite_vec(b.position)||!finite_vec(b.scale)||!std::isfinite(b.rotation.length_squared())||b.rotation.length_squared()<1e-12f) return false;
            for(int k=0;k<3;++k) {
                rs[i].pmin[k]=std::min(rs[i].pmin[k],b.position[k]);rs[i].pmax[k]=std::max(rs[i].pmax[k],b.position[k]);
                rs[i].smin[k]=std::min(rs[i].smin[k],b.scale[k]);rs[i].smax[k]=std::max(rs[i].smax[k],b.scale[k]);
            }
        }
    }
    std::vector<std::vector<Bone>> packed(frames.size(),std::vector<Bone>(n));
    auto quant=[](real_t v,real_t lo,real_t hi)->uint16_t {
        return hi>lo?(uint16_t)std::lround(std::clamp((v-lo)/(hi-lo),0.0f,1.0f)*65535):0;
    };
    for(size_t f=0;f<frames.size();++f) for(size_t i=0;i<n;++i) {
        const auto &b=frames[f].bones[i];auto &p=packed[f][i];const auto &r=rs[i];
        for(int k=0;k<3;++k) {
            p.ps[k]=quant(b.position[k],r.pmin[k],r.pmax[k]);
            p.ps[k+3]=quant(b.scale[k],r.smin[k],r.smax[k]);
        }
        Quaternion q=b.rotation.normalized();
        real_t v[4]={q.x,q.y,q.z,q.w};
        for(int k=0;k<4;++k) p.q[k]=(int16_t)std::lround(std::clamp(v[k],-1.0f,1.0f)*32767);
    }
    ranges=std::move(rs);data=std::move(packed);return true;
}
bool CompressedPoseSequence::sample(double frame,AnimationPose &out) const {
    if(data.empty()||!std::isfinite(frame)) return false;
    frame=std::clamp(frame,0.0,(double)data.size()-1);
    size_t a=(size_t)frame,b=std::min(a+1,data.size()-1);real_t t=(real_t)(frame-a);
    auto decode=[&](size_t f,size_t i) {
        const auto &p=data[f][i];const auto &r=ranges[i];AnimationBonePose bone;
        for(int k=0;k<3;++k) {
            bone.position[k]=r.pmin[k]+(r.pmax[k]-r.pmin[k])*(p.ps[k]/65535.0f);
            bone.scale[k]=r.smin[k]+(r.smax[k]-r.smin[k])*(p.ps[k+3]/65535.0f);
        }
        bone.rotation=Quaternion(p.q[0]/32767.0f,p.q[1]/32767.0f,p.q[2]/32767.0f,p.q[3]/32767.0f).normalized();
        return bone;
    };
    AnimationPose result;result.bones.resize(ranges.size());
    for(size_t i=0;i<ranges.size();++i) {
        auto x=decode(a,i),y=decode(b,i);
        result.bones[i]={x.position.lerp(y.position,t),x.rotation.slerp(y.rotation,t).normalized(),x.scale.lerp(y.scale,t)};
    }
    out=std::move(result);return true;
}
}
