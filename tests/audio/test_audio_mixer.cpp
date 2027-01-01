#include "servers/audio/audio_mixer.h"
#include <cassert>
int main(){mex::AudioMixer m;assert(m.add_bus("Music"));assert(m.configure_bus("Music",0.5f,0.0f,false,false));float s[]={1,1,0.5f,0.5f};assert(m.process("Music",s,2));assert(s[0]==0.5f&&s[1]==0.5f);assert(!m.set_output("Music","Missing"));assert(m.add_bus("SFX"));assert(m.set_output("SFX","Music"));assert(!m.set_output("Music","SFX"));assert(m.configure_bus("SFX",1,0,true,false));assert(m.process("SFX",s,2));assert(s[0]==0&&s[1]==0);}
