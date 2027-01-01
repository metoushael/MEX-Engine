#include "core/io/network/network_packet.h"
#include <cassert>
int main(){mex::net::PacketWriter w;w.write_u8(7);w.write_u16(0x1234);w.write_u32(0x12345678);w.write_float(3.5f);assert(w.write_string("MEX"));auto bytes=w.data();mex::net::PacketReader r(bytes);uint8_t a;uint16_t b;uint32_t c;float d;std::string s;assert(r.read_u8(a)&&a==7);assert(r.read_u16(b)&&b==0x1234);assert(r.read_u32(c)&&c==0x12345678);assert(r.read_float(d)&&d==3.5f);assert(r.read_string(s)&&s=="MEX");assert(r.remaining()==0);assert(!r.read_u8(a));}
