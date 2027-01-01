#pragma once
#include "core/typedefs.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <fstream>
#include <memory>
#include <thread>

// Disk decoding runs on a producer thread. The audio callback only consumes PCM.
class WavDiskStream {
public:
    struct Info { int rate=0,channels=0,bits=0,format=0,block=0; uint64_t offset=0,frames=0; };
    static bool inspect(const String &absolute_path,Info &info);
    static std::shared_ptr<WavDiskStream> open(const String &absolute_path,int mix_rate,double from,bool loop);
    ~WavDiskStream();
    bool read(double step,float &left,float &right); // audio thread, interpolated
    bool finished() const;
    double length_seconds() const { return info.rate>0?(double)info.frames/info.rate:0; }
private:
    static constexpr size_t CAPACITY=65536;
    std::array<float,CAPACITY*2> ring{};
    std::atomic<uint64_t> head{0},tail{0};
    std::atomic<bool> stop{false},eof{false};
    std::thread worker;
    Info info;
    String path;
    int rate=0;
    double start=0,fraction=0;
    bool loop=false;
    void produce();
};
String audio_disk_path(const String &path);
