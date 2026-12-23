from pathlib import Path
s=Path('TableTimeProbe21.cpp').read_text()
s=s[:s.index('// Reference sample-major order')]
s=s.replace('#include "TableTime21.h"','#include "TableTime21.h"\n#include "RenderTile22.h"\n#include "NoteFilterBank16.h"\n#include "PostVoiceSoA.h"')
s=s.replace('struct State{std::array<Voice,capacity> voices;};','''struct State{
 std::array<Voice,capacity> voices;
 infinity::filterbank::State filter;
 infinity::postsoa::Bank post;
 uint32_t rng=7654321; float freeMem=0,previous=0; double lfo=0;
 uint64_t retireCount=0,tailCount=0,activeFrames=0,releaseFrames=0;
};''')
s=s.replace('v={};v.calibration', '''v={};s.post.resetNote(slot);for(int k=2*slot;k<2*slot+2;++k){
 s.filter.preDc[k]=s.filter.bass[k]=s.filter.onePole[k]=0.f;
 s.filter.z1[k]=s.filter.z2[k]=s.filter.z3[k]=s.filter.z4[k]=0.;
 }v.calibration''')
s=s.replace('if(v.released&&v.env<.0001f){v.active=false;return false;}','if(v.released&&v.env<.0001f)return false;')
# force a fraction of release tails to actually retire during the benchmark
s=s.replace('v.musicalTail.next(v.env,1.8f*v.cachedTimingRatio','v.musicalTail.next(v.env,(slot%7==0?.014f:1.8f)*v.cachedTimingRatio')
# Remove scalar-only finishing from the prior fixture, stage into actual bank.
s=s[:s.index('std::array<float,2> finish(')]
Path('PacketProbe22.cpp').write_text(s)
