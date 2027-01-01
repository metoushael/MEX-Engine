#include "servers/audio/wav_disk_stream.h"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>

int main() {
    auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
    auto path=std::filesystem::temp_directory_path()/("mex-stream-test-"+std::to_string(stamp)+".wav");
    const unsigned char wav[]={
        'R','I','F','F',44,0,0,0,'W','A','V','E',
        'f','m','t',' ',16,0,0,0,1,0,1,0,68,172,0,0,136,88,1,0,2,0,16,0,
        'd','a','t','a',8,0,0,0,0,0,0,64,0,192,0,0
    };
    { std::ofstream f(path,std::ios::binary); f.write((const char *)wav,sizeof(wav)); }
    WavDiskStream::Info info;
    assert(WavDiskStream::inspect(path.string(),info));
    assert(info.rate==44100 && info.channels==1 && info.frames==4);
    auto stream=WavDiskStream::open(path.string(),44100,0,false); assert(stream);
    float l=0,r=0; bool ready=false;
    for (int i=0;i<1000 && !ready;++i) {
        ready=stream->read(1,l,r);
        if (!ready) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    assert(ready && l==r);
    stream.reset(); std::filesystem::remove(path);
    return 0;
}
