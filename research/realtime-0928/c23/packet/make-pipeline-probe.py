from pathlib import Path
import re
s=Path('../../candidate22/packet/PacketProbe22.cpp').read_text()
s=s.replace('#include "RenderTile22.h"','#include "RenderTile22.h"\n#include "PositivePair23.h"')
a=s.index('struct Context {');b=s.index('struct State{',a)
s=s[:a]+'using Context=infinity::tile23::PreparedPositivePair;\n'+s[b:]
# C22 fixture filter envelope is only needed during prepare.
s=s.replace('c.filterEnv=v.curvedFilter.next','const float filterEnv=v.curvedFilter.next').replace('4000+4000*c.filterEnv','4000+4000*filterEnv')
# In VCA replay "c" is VcaInput, not an oscillator record.
a=s.index('void replayPacked(');b=s.index('template<class Access>',a)
prefix,keep,suffix=s[:a],s[a:b],s[b:]
def convert(t):
    for source,target in {'mid':'post.raw','side':'post.rawSide','bypass':'post.bypass','bypassSide':'post.bypassSide','env':'post.envelope','fc':'post.voiceFc','gain':'stackLevel'}.items():
        t=re.sub(r'\bc(\[k\])?\.'+source+r'\b',lambda m:'c'+(m.group(1) or '')+'.'+target,t)
    return t
s=convert(prefix)+keep+convert(suffix)
# Shared candidate uses native production-prepared record layout in situ.
anchor='template<bool group>\nvoid oscillatorTile(Voice& v,int count,const Fixture& f,Context* c){'
assert s.count(anchor)==1
s=s.replace(anchor,'''template<bool group,bool shared=false>
void oscillatorTile(Voice& v,int count,const Fixture& f,Context* c){
 if constexpr(shared){
   std::array<infinity::tile23::PositiveStackView,2> bank{};
   for(int osc=0;osc<2;++osc)bank[osc]={f.r[osc].data(),f.logs[osc].data(),f.w[osc].data(),f.stereo[osc].data(),
      {f.frames[osc].data(),f.frames[osc].data()+9*512,f.frameMix},(f.tableMask&(1<<osc))==0};
   infinity::tile23::renderPreparedPair(v,count,bank,c,[&](size_t osc,int,Context& frame,float before,float beforeSide){
       if(osc==0)afterA(v,frame,f);else afterB(v,frame,f,before,beforeSide);
   });
   return;
 }''')
s=s.replace('void compact(State& s,','template<bool shared=false>\nvoid compact(State& s,')
a=s.index('template<bool shared=false>\nvoid compact')
b=s.index('template<class T>',a)
s=s[:a]+s[a:b].replace('oscillatorTile<true>','oscillatorTile<true,shared>')+s[b:]
# Full exact state parity vs raw C22 reference, including compact baseline.
s=s.replace('auto a=std::make_unique<State>(),b=std::make_unique<State>(),c=std::make_unique<State>();init(*a,f,n);init(*b,f,n);init(*c,f,n);',
'''auto a=std::make_unique<State>(),b=std::make_unique<State>(),c=std::make_unique<State>(),d=std::make_unique<State>();
     init(*a,f,n);init(*b,f,n);init(*c,f,n);init(*d,f,n);''')
s=s.replace('check(*a,*c);total+=len;first+=len;', '''check(*a,*c);compact<true>(*d,*packed,f,n,first,len,events,ll,rr);
       if(std::memcmp(l,ll,len*4)||std::memcmp(r,rr,len*4)){fprintf(stderr,"shared pair output mismatch rate=%.0f notes=%d first=%d\\n",rate,n,first);return 5;}
       check(*a,*d);total+=len;first+=len;''')
s=s.replace('if(method==2)compact','if(method==3)compact<true>(*s,*packed,f,n,b*buffer*4,buffer*4,events,l.data(),r.data());\n     else if(method==2)compact')
s=s.replace('(mode=="layout"?1:0);Fixture','(mode=="layout"?2:0);Fixture')
# Prefix reference comparison vs actual C22 compact layout adapter.
Path('PacketProbe23.cpp').write_text(s)
