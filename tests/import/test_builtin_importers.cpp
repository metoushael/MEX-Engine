#include "core/io/builtin_importers.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <vector>

static void put16(std::ofstream &f, unsigned v) { f.put((char)(v & 255)); f.put((char)((v >> 8) & 255)); }
static void put32(std::ofstream &f, unsigned v) { for (int i=0;i<4;i++) f.put((char)((v >> (8*i)) & 255)); }
int main() {
    namespace fs = std::filesystem;
    using namespace mex::io;
    const fs::path dir = fs::temp_directory_path() / "mex_builtin_importers_test";
    fs::remove_all(dir); fs::create_directories(dir);
    const fs::path obj = dir / "triangle.obj";
    { std::ofstream f(obj); f << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n"; }
    ImportRegistry registry; assert(register_builtin_importers(registry));
    ImportPipeline pipeline(registry);
    auto model = pipeline.run(obj, dir / "imported" / "triangle.obj");
    assert(model.success && model.metadata.at("vertices") == "3" && model.metadata.at("faces") == "1");
    const fs::path wav = dir / "tone.wav";
    { std::ofstream f(wav, std::ios::binary); f.write("RIFF",4); put32(f, 40); f.write("WAVEfmt ",8); put32(f,16); put16(f,1); put16(f,2); put32(f,44100); put32(f,176400); put16(f,4); put16(f,16); f.write("data",4); put32(f,4); put16(f,0); put16(f,0); }
    auto audio = pipeline.run(wav, dir / "imported" / "tone.wav");
    assert(audio.success && audio.metadata.at("sample_rate") == "44100" && audio.metadata.at("channels") == "2");
    // PNG minimaliste avec signature et IHDR : l'importeur valide l'en-tête et les dimensions.
    const fs::path png = dir / "pixel.png";
    { std::ofstream f(png, std::ios::binary); const unsigned char data[] = {
        137,80,78,71,13,10,26,10, 0,0,0,13, 'I','H','D','R',
        0,0,0,1, 0,0,0,1, 8,6,0,0,0, 0,0,0,0
    }; f.write(reinterpret_cast<const char *>(data), sizeof(data)); }
    auto texture = pipeline.run(png, dir / "imported" / "pixel.png");
    assert(texture.success && texture.metadata.at("format") == "PNG");
    assert(texture.metadata.at("width") == "1" && texture.metadata.at("height") == "1");
    const fs::path invalid = dir / "broken.obj";
    { std::ofstream f(invalid); f << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 99\n"; }
    assert(!pipeline.run(invalid, dir / "bad.obj").success);
    fs::remove_all(dir);
}
