#pragma once
#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace mex {
struct AudioBus {
    std::string name;
    std::string output = "Master";
    float gain = 1.0f;
    float pan = 0.0f;
    bool muted = false;
    bool solo = false;
};
class AudioMixer {
public:
    AudioMixer();
    bool add_bus(std::string name, std::string output = "Master");
    bool remove_bus(const std::string &name);
    bool configure_bus(const std::string &name, float gain, float pan, bool muted, bool solo);
    bool set_output(const std::string &name, const std::string &output);
    const AudioBus *get_bus(const std::string &name) const;
    // Interleaved stereo float samples. Applies bus gain/pan/mute/solo and routes to Master.
    bool process(const std::string &bus, float *stereo, std::size_t frames) const;
    std::vector<std::string> bus_names() const;
private:
    std::unordered_map<std::string, AudioBus> buses;
    bool has_solo() const;
};
} // namespace mex
