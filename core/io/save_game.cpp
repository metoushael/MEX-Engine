#include "core/io/save_game.h"
#include <array>
#include <fstream>
#include <limits>
namespace mex::io {
namespace { constexpr std::array<char,8> magic{'M','E','X','S','A','V','E','1'};
void put32(std::ostream&o,std::uint32_t v){for(int i=0;i<4;++i)o.put(static_cast<char>((v>>(i*8))&255));}
void put64(std::ostream&o,std::uint64_t v){for(int i=0;i<8;++i)o.put(static_cast<char>((v>>(i*8))&255));}
bool get32(std::istream&i,std::uint32_t&v){v=0;for(int n=0;n<4;++n){int c=i.get();if(c==EOF)return false;v|=static_cast<std::uint32_t>(static_cast<unsigned char>(c))<<(n*8);}return true;}
bool get64(std::istream&i,std::uint64_t&v){v=0;for(int n=0;n<8;++n){int c=i.get();if(c==EOF)return false;v|=static_cast<std::uint64_t>(static_cast<unsigned char>(c))<<(n*8);}return true;}
}
bool SaveGame::write(const std::filesystem::path &path,const std::vector<std::uint8_t>&payload,std::uint32_t version){
 std::error_code ec; if(!path.parent_path().empty())std::filesystem::create_directories(path.parent_path(),ec); if(ec)return false;
 auto temp=path;temp += ".tmp";{std::ofstream out(temp,std::ios::binary|std::ios::trunc);if(!out)return false;out.write(magic.data(),magic.size());put32(out,version);put64(out,payload.size());if(!payload.empty())out.write(reinterpret_cast<const char*>(payload.data()),static_cast<std::streamsize>(payload.size()));out.flush();if(!out){out.close();std::filesystem::remove(temp,ec);return false;}}
 std::filesystem::rename(temp,path,ec);if(ec){std::filesystem::remove(path,ec);ec.clear();std::filesystem::rename(temp,path,ec);}if(ec){std::filesystem::remove(temp,ec);return false;}return true;
}
bool SaveGame::read(const std::filesystem::path&path,SaveGameInfo&out,std::uint64_t max_size){
 std::ifstream in(path,std::ios::binary);if(!in)return false;std::array<char,8> got{};in.read(got.data(),got.size());if(!in||got!=magic)return false;std::uint32_t version=0;std::uint64_t size=0;if(!get32(in,version)||!get64(in,size)||size>max_size||size>static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()))return false;
 std::vector<std::uint8_t> data(static_cast<std::size_t>(size));if(size)in.read(reinterpret_cast<char*>(data.data()),static_cast<std::streamsize>(size));if(!in)return false;if(in.peek()!=EOF)return false;out.version=version;out.payload=std::move(data);return true;
}
}
