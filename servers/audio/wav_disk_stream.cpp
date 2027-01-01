#include "servers/audio/wav_disk_stream.h"
#include "core/config/project_settings.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <limits>

String audio_disk_path(const String &path) {
    auto *settings=ProjectSettings::get_singleton();
    return settings?settings->globalize_path(path):path;
}
namespace {
uint16_t u16(const unsigned char *p) { return (uint16_t)(p[0]|(p[1]<<8)); }
uint32_t u32(const unsigned char *p) { return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24); }
bool header(std::ifstream &f,WavDiskStream::Info &out) {
    unsigned char h[12]; if (!f.read((char *)h,12) || std::memcmp(h,"RIFF",4) || std::memcmp(h+8,"WAVE",4)) return false;
    WavDiskStream::Info info; bool fmt=false, data=false;
    for (int chunks=0;chunks<4096 && f;++chunks) {
        unsigned char c[8]; if (!f.read((char *)c,8)) break;
        uint32_t size=u32(c+4); const std::streamoff pos=static_cast<std::streamoff>(f.tellg()); if (pos<0) return false;
        uint32_t consumed=0;
        if (!std::memcmp(c,"fmt ",4)) {
            unsigned char b[16]; if (size<16 || !f.read((char *)b,16)) return false;
            info.format=u16(b); info.channels=u16(b+2); info.rate=(int)u32(b+4);
            info.block=u16(b+12); info.bits=u16(b+14);
            fmt=true; consumed=16;
        } else if (!std::memcmp(c,"data",4)) {
            info.offset=(uint64_t)pos; data=true;
            if (fmt && info.block>0) { info.frames=size/info.block; break; }
        }
        f.seekg(static_cast<std::streamoff>(size - consumed) + static_cast<std::streamoff>(size & 1u), std::ios::cur);
    }
    if (!fmt || !data || info.rate<8000 || info.rate>192000 || (info.channels!=1 && info.channels!=2) ||
        !((info.format==1 && (info.bits==16||info.bits==24||info.bits==32)) || (info.format==3 && info.bits==32)) ||
        info.block!=info.channels*(info.bits/8) || !info.frames) return false;
    f.clear(); f.seekg(0,std::ios::end); auto end=f.tellg();
    if (end<0 || info.offset>(uint64_t)end || info.frames>(uint64_t(end)-info.offset)/(unsigned)info.block) return false;
    out=info; return true;
}
float decode(const unsigned char *p,int bits,int format) {
    if (format==3) { uint32_t u=u32(p); float f; std::memcpy(&f,&u,4); return std::isfinite(f)?f:0; }
    if (bits==16) return (int16_t)u16(p)/32768.f;
    if (bits==24) {
        int32_t n=(int32_t)(p[0]|(p[1]<<8)|(p[2]<<16)); if (n&0x800000) n-=0x1000000;
        return n/8388608.f;
    }
    return (int32_t)u32(p)/2147483648.f;
}
}
bool WavDiskStream::inspect(const String &path,Info &info) {
    std::ifstream f(std::filesystem::u8path(path),std::ios::binary); return f && header(f,info);
}
std::shared_ptr<WavDiskStream> WavDiskStream::open(const String &path,int rate,double from,bool loop) {
    Info info;
    if (rate<=0 || !std::isfinite(from) || from<0 || !inspect(path,info) || from>=double(info.frames)/info.rate) return {};
    auto s=std::shared_ptr<WavDiskStream>(new WavDiskStream);
    s->info=info; s->path=path; s->rate=rate; s->start=from; s->loop=loop;
    s->worker=std::thread([ptr=s.get()] { ptr->produce(); }); return s;
}
WavDiskStream::~WavDiskStream() { stop.store(true); if (worker.joinable()) worker.join(); }
void WavDiskStream::produce() {
    std::ifstream f(std::filesystem::u8path(path),std::ios::binary);
    if (!f) { eof.store(true,std::memory_order_release); return; }
    auto seek=[&](uint64_t frame) {
        f.clear(); f.seekg((std::streamoff)(info.offset+frame*info.block));
    };
    uint64_t index=std::min(info.frames-1,(uint64_t)(start*info.rate));
    seek(index);
    auto frame=[&](float &l,float &r) {
        unsigned char b[8]; if (!f.read((char *)b,info.block)) return false;
        l=decode(b,info.bits,info.format);
        r=info.channels==2?decode(b+info.bits/8,info.bits,info.format):l; return true;
    };
    float a=0,b=0,c=0,d=0;
    if (!frame(a,b)) { eof.store(true,std::memory_order_release); return; }
    uint64_t next=index+1;
    auto advance=[&]() {
        if (next>=info.frames) { if (!loop) return false; seek(0); next=0; }
        if (!frame(c,d)) return false; ++next; return true;
    };
    bool have_next=advance();
    if (!have_next) { c=a; d=b; }
    double phase=0, step=(double)info.rate/rate;
    uint64_t write=0;
    while (!stop.load(std::memory_order_relaxed)) {
        if (write-tail.load(std::memory_order_acquire)>=CAPACITY) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1)); continue;
        }
        size_t at=(size_t)(write%CAPACITY)*2;
        ring[at]=a+(c-a)*(float)phase; ring[at+1]=b+(d-b)*(float)phase;
        head.store(++write,std::memory_order_release);
        phase+=step;
        while (phase>=1) {
            phase-=1;
            if (!have_next) { eof.store(true,std::memory_order_release); return; }
            a=c; b=d; have_next=advance();
            if (!have_next) { c=a; d=b; }
        }
    }
}
bool WavDiskStream::read(double step,float &l,float &r) {
    uint64_t read=tail.load(std::memory_order_relaxed), available=head.load(std::memory_order_acquire)-read;
    if (!available || (available<2 && !eof.load(std::memory_order_acquire))) return false;
    double next=fraction+std::clamp(step,.01,16.0);
    uint64_t consume=(uint64_t)next;
    if (consume>=available && !eof.load(std::memory_order_acquire)) return false;
    size_t a=(size_t)(read%CAPACITY)*2, b=(size_t)((read+(available>1?1:0))%CAPACITY)*2;
    l=ring[a]+(ring[b]-ring[a])*(float)fraction;
    r=ring[a+1]+(ring[b+1]-ring[a+1])*(float)fraction;
    tail.store(read+std::min(consume,available),std::memory_order_release);
    fraction=next-consume; return true;
}
bool WavDiskStream::finished() const {
    return eof.load(std::memory_order_acquire) && tail.load(std::memory_order_acquire)==head.load(std::memory_order_acquire);
}
