#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
namespace mex::multiplayer {
class MultiplayerSynchronizer { public: using Capture=std::function<std::vector<std::uint8_t>()>; using Apply=std::function<void(const std::vector<std::uint8_t>&)>; void set_callbacks(Capture c,Apply a){capture=std::move(c);apply=std::move(a);} void set_interval(std::uint32_t ms)noexcept{interval_ms=ms;} std::uint32_t interval()const noexcept{return interval_ms;} std::vector<std::uint8_t> capture_state()const; bool apply_state(const std::vector<std::uint8_t>&data)const; private: std::uint32_t interval_ms=50; Capture capture; Apply apply; };
}
