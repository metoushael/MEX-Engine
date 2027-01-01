#pragma once
#include <string>
#include <vector>
namespace mex::editor {
struct ImportItem { std::string path; bool selected=false; bool reimport=true; };
struct ImportDockState { std::vector<ImportItem> items; std::string path_buffer; int selected=-1; bool show_advanced=false; bool generate_mipmaps=true; bool compress_textures=true; bool generate_lods=true; float quality=0.85f; };
void draw_import_dock(ImportDockState &state);
}
