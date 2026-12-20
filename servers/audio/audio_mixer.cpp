#include "audio_mixer.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>
namespace mex {
AudioMixer::AudioMixer() { buses.emplace("Master", AudioBus{"Master", "", 1, 0, false, false}); }
bool AudioMixer::add_bus(std::string name, std::string output) {
    if (name.empty() || name == "Master" || buses.contains(name) || !buses.contains(output)) return false;
    buses.emplace(name, AudioBus{name, std::move(output)}); return true;
}
bool AudioMixer::remove_bus(const std::string &name) {
    if (name == "Master" || !buses.contains(name)) return false;
    for (auto &[_, b] : buses) if (b.output == name) b.output = "Master";
    buses.erase(name); return true;
}
bool AudioMixer::configure_bus(const std::string &name, float gain, float pan, bool muted, bool solo) {
    auto it=buses.find(name); if(it==buses.end() || !std::isfinite(gain) || !std::isfinite(pan) || gain<0) return false;
    it->second.gain=gain; it->second.pan=std::clamp(pan,-1.0f,1.0f); it->second.muted=muted; it->second.solo=solo; return true;
}
bool AudioMixer::set_output(const std::string &name, const std::string &output) {
    auto it=buses.find(name); if(it==buses.end() || name=="Master" || !buses.contains(output) || name==output) return false;
    std::string cursor=output; std::unordered_set<std::string> visited;
    while(!cursor.empty()) { if(cursor==name || !visited.insert(cursor).second) return false; auto p=buses.find(cursor); if(p==buses.end()) return false; cursor=p->second.output; }
    it->second.output=output; return true;
}
const AudioBus *AudioMixer::get_bus(const std::string &name) const { auto it=buses.find(name); return it==buses.end()?nullptr:&it->second; }
bool AudioMixer::has_solo() const { for(const auto &[_,b]:buses) if(b.solo) return true; return false; }
bool AudioMixer::process(const std::string &name, float *data, std::size_t frames) const {
    auto it=buses.find(name); if(it==buses.end() || (!data && frames)) return false;
    if (frames == 0) return true;
    const auto &b=it->second; if(b.muted || (has_solo() && !b.solo && name!="Master")) { std::fill(data,data+frames*2,0.0f); return true; }
    const float left=b.gain*(b.pan>0?1.0f-b.pan:1.0f); const float right=b.gain*(b.pan<0?1.0f+b.pan:1.0f);
    for(std::size_t i=0;i<frames;++i) { data[i*2]*=left; data[i*2+1]*=right; }
    return true;
}
std::vector<std::string> AudioMixer::bus_names() const { std::vector<std::string> n; n.reserve(buses.size()); for(const auto &[k,_]:buses)n.push_back(k); std::sort(n.begin(),n.end()); return n; }
} // namespace mex
