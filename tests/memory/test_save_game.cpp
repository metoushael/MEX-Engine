#include "core/io/save_game.h"
#include <cassert>
#include <filesystem>
int main(){auto p=std::filesystem::temp_directory_path()/"mex-save-test.dat";std::vector<std::uint8_t> bytes{1,2,3,4};assert(mex::io::SaveGame::write(p,bytes,3));mex::io::SaveGameInfo info;assert(mex::io::SaveGame::read(p,info));assert(info.version==3&&info.payload==bytes);std::filesystem::remove(p);}
