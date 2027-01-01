#include "servers/audio/audio_stream_decoder.h"
#include "servers/audio_server.h"
#include <utility>

bool AudioStreamDecoder::decode_to_stereo(const std::vector<uint8_t> &encoded, std::vector<float> &stereo) {
    AudioServer *server = AudioServer::get_singleton();
    if (!server || encoded.empty()) return false;
    std::vector<float> decoded;
    if (!server->decode(encoded, decoded) || decoded.empty() || decoded.size() % 2 != 0) return false;
    stereo = std::move(decoded);
    return true;
}
