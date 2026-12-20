#pragma once
#include <cstdint>
#include <vector>

// Adaptateur vers les décodeurs WAV/Ogg/MP3 déjà possédés par AudioServer.
// Aucun second lecteur ni aucune seconde implémentation de codec n'est créé.
class AudioStreamDecoder {
public:
    static bool decode_to_stereo(const std::vector<uint8_t> &encoded, std::vector<float> &stereo);
};
