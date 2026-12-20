#include "core/io/builtin_importers.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cmath>
#include <stdexcept>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>

namespace mex::io {
namespace {
std::string lower_extension(const std::filesystem::path &path) {
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return ext;
}

ImportResult copy_validated(const std::filesystem::path &source, const std::filesystem::path &destination,
        std::unordered_map<std::string, std::string> metadata) {
    std::error_code ec;
    const auto parent = destination.parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, ec);
    if (ec) return {false, {}, "Impossible de créer le dossier de destination: " + ec.message(), {}};
    std::filesystem::copy_file(source, destination, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) return {false, {}, "Copie de la ressource impossible: " + ec.message(), {}};
    return {true, destination, {}, std::move(metadata)};
}

uint16_t read_u16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
uint32_t read_u32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
}

bool ObjModelImporter::supports(const std::filesystem::path &source) const { return lower_extension(source) == ".obj"; }

ImportResult ObjModelImporter::import_resource(const std::filesystem::path &source,
        const std::filesystem::path &destination, const ImportOptions &) {
    std::ifstream file(source);
    if (!file) return {false, {}, "Impossible d'ouvrir le fichier OBJ", {}};
    uint64_t vertices = 0, faces = 0;
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream input(line);
        std::string tag;
        input >> tag;
        if (tag == "v") {
            double x, y, z;
            if (!(input >> x >> y >> z) || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
                return {false, {}, "Sommet OBJ invalide", {}};
            ++vertices;
        } else if (tag == "f") {
            std::string token;
            unsigned corners = 0;
            while (input >> token) {
                const size_t slash = token.find('/');
                const std::string index_text = token.substr(0, slash);
                if (index_text.empty()) return {false, {}, "Indice de face OBJ vide", {}};
                long long index = 0;
                try { size_t used = 0; index = std::stoll(index_text, &used); if (used != index_text.size()) throw std::invalid_argument("index"); }
                catch (...) { return {false, {}, "Indice de face OBJ invalide", {}}; }
                const uint64_t magnitude = index < 0 ? (uint64_t)(-(index + 1)) + 1u : (uint64_t)index;
                if (index == 0 || magnitude > vertices)
                    return {false, {}, "Indice de face OBJ hors limites", {}};
                ++corners;
            }
            if (corners < 3) return {false, {}, "Une face OBJ doit avoir au moins trois sommets", {}};
            ++faces;
        }
    }
    if (!file.eof() || vertices == 0 || faces == 0)
        return {false, {}, "OBJ vide ou lecture interrompue (sommets et faces requis)", {}};
    return copy_validated(source, destination, {{"format", "OBJ"}, {"vertices", std::to_string(vertices)}, {"faces", std::to_string(faces)}});
}


bool TextureImporter::supports(const std::filesystem::path &source) const {
    const auto ext = lower_extension(source);
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga";
}

ImportResult TextureImporter::import_resource(const std::filesystem::path &source,
        const std::filesystem::path &destination, const ImportOptions &) {
    std::ifstream file(source, std::ios::binary | std::ios::ate);
    if (!file) return {false, {}, "Impossible d'ouvrir l'image", {}};
    const auto end = file.tellg();
    if (end < 18 || static_cast<uint64_t>(end) > 512ull * 1024ull * 1024ull)
        return {false, {}, "Taille d'image invalide ou supérieure à 512 Mio", {}};
    std::vector<uint8_t> b(static_cast<size_t>(end));
    file.seekg(0);
    file.read(reinterpret_cast<char *>(b.data()), static_cast<std::streamsize>(b.size()));
    if (!file) return {false, {}, "Lecture d'image interrompue", {}};

    const auto ext = lower_extension(source);
    uint32_t width = 0, height = 0;
    std::string format;
    if (ext == ".png") {
        static constexpr uint8_t sig[] = {137,80,78,71,13,10,26,10};
        if (b.size() < 24 || !std::equal(std::begin(sig), std::end(sig), b.begin()) ||
                std::string(reinterpret_cast<const char *>(b.data() + 12), 4) != "IHDR")
            return {false, {}, "En-tête PNG invalide", {}};
        width = (uint32_t(b[16]) << 24) | (uint32_t(b[17]) << 16) | (uint32_t(b[18]) << 8) | b[19];
        height = (uint32_t(b[20]) << 24) | (uint32_t(b[21]) << 16) | (uint32_t(b[22]) << 8) | b[23];
        format = "PNG";
    } else if (ext == ".bmp") {
        if (b.size() < 54 || b[0] != 'B' || b[1] != 'M' || read_u32(b.data() + 14) < 40)
            return {false, {}, "En-tête BMP invalide", {}};
        const int32_t w = static_cast<int32_t>(read_u32(b.data() + 18));
        const int32_t h = static_cast<int32_t>(read_u32(b.data() + 22));
        if (w <= 0 || h == 0 || h == std::numeric_limits<int32_t>::min())
            return {false, {}, "Dimensions BMP invalides", {}};
        width = static_cast<uint32_t>(w); height = static_cast<uint32_t>(h < 0 ? -h : h); format = "BMP";
    } else if (ext == ".tga") {
        width = read_u16(b.data() + 12); height = read_u16(b.data() + 14);
        const uint8_t type = b[2];
        if (!width || !height || !(type == 2 || type == 3 || type == 10 || type == 11))
            return {false, {}, "En-tête TGA non pris en charge", {}};
        format = "TGA";
    } else {
        if (b.size() < 4 || b[0] != 0xff || b[1] != 0xd8)
            return {false, {}, "Signature JPEG invalide", {}};
        size_t i = 2;
        while (i + 4 <= b.size()) {
            while (i < b.size() && b[i] != 0xff) ++i;
            while (i < b.size() && b[i] == 0xff) ++i;
            if (i >= b.size()) break;
            const uint8_t marker = b[i++];
            if (marker == 0xd9 || marker == 0xda) break;
            if (i + 2 > b.size()) break;
            const uint16_t length = read_u16(reinterpret_cast<const uint8_t *>("\\0\\0")); // replaced below
            (void)length;
            const uint16_t segment = static_cast<uint16_t>((uint16_t(b[i]) << 8) | b[i + 1]);
            if (segment < 2 || i + segment > b.size()) return {false, {}, "Segment JPEG tronqué", {}};
            const bool sof = (marker >= 0xc0 && marker <= 0xc3) || (marker >= 0xc5 && marker <= 0xc7) ||
                    (marker >= 0xc9 && marker <= 0xcb) || (marker >= 0xcd && marker <= 0xcf);
            if (sof) {
                if (segment < 7) return {false, {}, "Segment SOF JPEG invalide", {}};
                height = static_cast<uint32_t>((uint16_t(b[i + 3]) << 8) | b[i + 4]);
                width = static_cast<uint32_t>((uint16_t(b[i + 5]) << 8) | b[i + 6]);
                break;
            }
            i += segment;
        }
        if (!width || !height) return {false, {}, "Dimensions JPEG introuvables", {}};
        format = "JPEG";
    }
    if (!width || !height || uint64_t(width) * uint64_t(height) > 268435456ull)
        return {false, {}, "Dimensions d'image nulles ou excessives", {}};
    return copy_validated(source, destination, {{"format", format}, {"width", std::to_string(width)},
            {"height", std::to_string(height)}, {"source_bytes", std::to_string(b.size())}});
}

bool WavAudioImporter::supports(const std::filesystem::path &source) const { return lower_extension(source) == ".wav" || lower_extension(source) == ".wave"; }

ImportResult WavAudioImporter::import_resource(const std::filesystem::path &source,
        const std::filesystem::path &destination, const ImportOptions &) {
    std::ifstream file(source, std::ios::binary | std::ios::ate);
    if (!file) return {false, {}, "Impossible d'ouvrir le fichier WAV", {}};
    const auto end = file.tellg();
    if (end < 12 || (uint64_t)end > (uint64_t)std::numeric_limits<uint32_t>::max() + 8)
        return {false, {}, "Taille WAV invalide", {}};
    std::vector<uint8_t> bytes((size_t)end);
    file.seekg(0);
    file.read(reinterpret_cast<char *>(bytes.data()), (std::streamsize)bytes.size());
    if (!file || std::string((char *)bytes.data(), 4) != "RIFF" || std::string((char *)bytes.data() + 8, 4) != "WAVE")
        return {false, {}, "Signature RIFF/WAVE invalide", {}};
    const uint64_t declared_end = (uint64_t)read_u32(bytes.data() + 4) + 8;
    if (declared_end > bytes.size() || declared_end < 12) return {false, {}, "Taille RIFF incohérente", {}};
    bool have_fmt = false, have_data = false;
    uint32_t data_size = 0;
    uint16_t format = 0, channels = 0, bits = 0, block_align = 0;
    uint32_t sample_rate = 0;
    size_t offset = 12;
    while (offset + 8 <= declared_end) {
        const uint8_t *header = bytes.data() + offset;
        const uint32_t chunk_size = read_u32(header + 4);
        const uint64_t payload = (uint64_t)offset + 8;
        const uint64_t next = payload + chunk_size + (chunk_size & 1u);
        if (next > declared_end) return {false, {}, "Chunk WAV tronqué", {}};
        if (std::string((const char *)header, 4) == "fmt ") {
            if (chunk_size < 16) return {false, {}, "Chunk fmt WAV trop court", {}};
            format = read_u16(bytes.data() + payload);
            channels = read_u16(bytes.data() + payload + 2);
            sample_rate = read_u32(bytes.data() + payload + 4);
            block_align = read_u16(bytes.data() + payload + 12);
            bits = read_u16(bytes.data() + payload + 14);
            have_fmt = true;
        } else if (std::string((const char *)header, 4) == "data") {
            have_data = chunk_size > 0;
            data_size = chunk_size;
        }
        offset = (size_t)next;
    }
    const bool supported_format = format == 1 || format == 3; // PCM entier ou IEEE float
    const bool supported_bits = format == 1 ? (bits == 8 || bits == 16 || bits == 24 || bits == 32) : (bits == 32 || bits == 64);
    if (!have_fmt || !have_data || !supported_format || !supported_bits || channels == 0 || channels > 8 || sample_rate == 0 ||
            block_align != channels * (bits / 8) || data_size % block_align != 0)
        return {false, {}, "Format WAV non pris en charge ou métadonnées invalides", {}};
    return copy_validated(source, destination, {{"format", "WAVE"}, {"codec", format == 1 ? "PCM" : "IEEE_FLOAT"},
        {"channels", std::to_string(channels)}, {"sample_rate", std::to_string(sample_rate)}, {"bits_per_sample", std::to_string(bits)}});
}

bool register_builtin_importers(ImportRegistry &registry) {
    return registry.register_importer(std::make_shared<ObjModelImporter>()) &&
            registry.register_importer(std::make_shared<TextureImporter>()) &&
            registry.register_importer(std::make_shared<WavAudioImporter>());
}

} // namespace mex::io
