from pathlib import Path
s=Path('../../candidate23/packet/PacketProbe23.cpp').read_text()
s=s.replace('#include "PositivePair23.h"','#include "PositivePair23.h"\n#include "FrameTile24.h"\n#include "OscPost23.h"')
# Model production note coefficient preparation before filter integration.
s=s.replace('c.post.envelope=v.env;c.post.voiceFc=4000+4000*filterEnv;','''c.post.envelope=v.env;c.post.voiceFc=4000+4000*filterEnv;
 v.filterCoefficients.update(c.post.voiceFc,f.sr,1,true,true);
 c.post.voiceG=v.filterCoefficients.g;c.post.voiceOnePole=v.filterCoefficients.onePole;''')
s=s.replace('v.filterCoefficients.update(c.post.voiceFc,f.sr,1,true,true);\n v.svf.prepare(v.filterCoefficients.g,1.4142f-.2f*1.34f);','v.svf.prepare(c.post.voiceG,1.4142f-.2f*1.34f);')
s=s.replace('frame.onePole[i]=v.filterCoefficients.onePole','frame.onePole[i]=c.post.voiceOnePole')
# Use exact extracted source oscillator post stages. Varying body and bypass control
# may be applied only per frame; fixture keeps them fixed in tile like actual source.
a=s.index('void afterA(');b=s.index('template<bool direct=false>',a)
s=s[:a]+'''struct PanFixture {void apply(float&,float&)const noexcept{}};
void afterA(Voice& v,Context& c,const Fixture& f){
 infinity::tile23::finishA(v,c.post.raw,c.post.rawSide,c.post.bypass,c.post.bypassSide,0.f,0.f,
  .8f,c.stackLevel[0],c.width[0],c.freq,true,{16,16,96,1.f/96,.12f,.08f,.8f,1.},PanFixture{},f.sig);
}
void afterB(Voice& v,Context& c,const Fixture& f,float before,float beforeSide){
 infinity::tile23::finishB(v,c.post.raw,c.post.rawSide,c.post.bypass,c.post.bypassSide,before,beforeSide,
  .8f,c.stackLevel[1],c.width[1],c.freq,{16,16,96,1.f/96,.09f,.07f,.8f,1.},PanFixture{},f.sig);
}
'''+s[b:]
# Stress explicit zero-gain dispatch and canonical central-only phase advancement.
s=s.replace('double sr;int tableMask;float frameMix;int octaves;','double sr;int tableMask;float frameMix;int octaves; bool fallbackStress=false;')
s=s.replace('c.width[0]=.73f', '''if(f.fallbackStress&&(t+slot*13)%113==0)c.stackLevel[slot%2]=0.f;
 c.width[0]=.73f''')
a='''  if(f.tableMask&(1<<i)){
   const infinity::BuiltinFrameRead frame'''
assert s.count(a)==1
s=s.replace(a,'''  if(c.stackLevel[i]==0.f){
    auto& p=i?v.phaseB.main():v.phaseA.main();
    p+=c.rate[i]*f.r[i][0];if(p<0.||p>=1.)p-=std::floor(p);
  }else if(f.tableMask&(1<<i)){
   const infinity::BuiltinFrameRead frame''',1)
# Frame-major actual scheduler (same logic as source patch). Force non-pair fallbacks
# on selected otherwise-positive records too, exercising short prefix flush.
a='template<class T> bool eq'
assert s.count(a)==1
s=s.replace(a,'''using Tile24=infinity::tile24::Tile<Context>;
using TileWork=infinity::tile24::Work;
struct Scratch24 {
 Tile24 tile;
 std::array<Global,8> capture;
 uint64_t tiles=0,full=0,shorts=0,retireStops=0,fallbacks=0,zeroGainFallbacks=0,run8=0,runShort=0,immediate=0;
};
void frameMajor(State& s,Scratch24& scratch,const Fixture& f,int n,int first,int len,bool events,float* l,float* r){
 const auto render=[&](size_t slot,int count,Context* data,int){
   if(count==8)++scratch.run8;else ++scratch.runShort;
   oscillatorTile<true,true>(s.voices[slot],count,f,data);
 };
 const auto single=[&](int t){
   ++scratch.immediate;reference(s,f,n,t,1,events,l+t-first,r+t-first);
 };
 for(int t=first;t<first+len;){
   // Same source contract: do not cross a MIDI offset, expired tail or
   // callback-end boundary. No phase work is deferred across a MIDI event.
   const bool due=events&&(t%257==0||t%1807==0);
   bool shortTail=false;
   for(const auto& v:s.voices)if(v.retireRemaining>0&&v.retireRemaining<8){shortTail=true;break;}
   if(due||shortTail||n<8||first+len-t<8||nextEvent(t,events)<t+8){single(t++);continue;}
   scratch.tile.reset();int count=0;
   for(;count<8;){
     const int k=count,frame=t+k;
     scratch.capture[k]=capture(s,f,frame);
     for(int i=0;i<capacity;++i){
       auto& v=s.voices[i];auto& item=scratch.tile.notes[i][k];
       if(v.retireRemaining>0){scratch.tile.mark(i,k,TileWork::tail);continue;}
       if(!v.active)continue;
       if(!prepare(v,item,f,i,frame)){scratch.tile.mark(i,k,TileWork::retire);continue;}
       const bool zero=item.stackLevel[0]==0.f||item.stackLevel[1]==0.f;
       const bool forced=f.fallbackStress&&((frame+11*i)%97==0);
       if(zero||forced){
         ++scratch.fallbacks;if(zero)++scratch.zeroGainFallbacks;
         scratch.tile.flush(i,k,render);oscillate(v,item,f);scratch.tile.mark(i,k,TileWork::ready);
       }else scratch.tile.mark(i,k,TileWork::pendingPair);
     }
     ++count;if(scratch.tile.stop){++scratch.retireStops;break;}
   }
   ++scratch.tiles;if(count==8)++scratch.full;else ++scratch.shorts;
   scratch.tile.flushAll(count,render);
   for(int k=0;k<count;++k){
     Work work[capacity]{};
     for(int i=0;i<capacity;++i)switch(scratch.tile.work[i][k]){
       case TileWork::ready:work[i]=Work::sound;break;
       case TileWork::retire:work[i]=Work::retire;break;
       case TileWork::tail:work[i]=Work::tail;break;
       case TileWork::pendingPair:std::abort();
       default:break;
     }
     replay(s,f,scratch.capture[k],work,[&](int slot)->const Context&{return scratch.tile.notes[slot][k];},l[t+k-first],r[t+k-first]);
   }
   t+=count;
 }
}
'''+a,1)
# Additional explicit exact state checks (no reading padding of broad aggregates).
a='''   if(!eq(x.phaseA.lanes,y.phaseA.lanes)'''
s=s.replace(a,'''   if(!eq(x.signature,y.signature)||!eq(x.unisonFades,y.unisonFades)||
      !eq(x.filterCoefficients.g,y.filterCoefficients.g)||!eq(x.filterCoefficients.onePole,y.filterCoefficients.onePole)||
      !eq(x.filterCoefficients.anchorFrequency,y.filterCoefficients.anchorFrequency))std::abort();
'''+a,1)
# Replace original parity with focused comparison + forced fallback and zero gain.
a=s.index(' if(mode=="parity"){');b=s.index(' printf("rate,notes',a)
s=s[:a]+''' auto fm=std::make_unique<Scratch24>();
 if(mode=="parity"){
   uint64_t total=0,retired=0,tails=0,active=0,released=0;
   for(double rate:{44100.,48000.,96000.})for(int n:{4,8,24})for(int mask:{0,1,3})for(int oct:{0,2})for(bool events:{false,true})for(bool stress:{false,true}){
     Fixture f(rate*4,mask,.37f,oct);f.fallbackStress=stress;
     auto ref=std::make_unique<State>(),candidate=std::make_unique<State>();init(*ref,f,n);init(*candidate,f,n);
     for(int first=0;first<16384;){const int len=std::min(16384-first,1+(first*31%521));float l[522],r[522],ll[522],rr[522];
       reference(*ref,f,n,first,len,events,l,r);frameMajor(*candidate,*fm,f,n,first,len,events,ll,rr);
       if(std::memcmp(l,ll,len*4)||std::memcmp(r,rr,len*4)){fprintf(stderr,"frameMAJOR mismatch rate=%.0f n=%d mask=%d oct=%d events=%d stress=%d first=%d\\n",rate,n,mask,oct,events,stress,first);return 6;}
       check(*ref,*candidate);total+=len;first+=len;
     }
     retired+=ref->retireCount;tails+=ref->tailCount;active+=ref->activeFrames;released+=ref->releaseFrames;
   }
   fprintf(stderr,"exact stereo frames=%llu active note frames=%llu released=%llu retire events=%llu retirement fade frames=%llu scratch bytes=%zu\\n",(unsigned long long)total,(unsigned long long)active,(unsigned long long)released,(unsigned long long)retired,(unsigned long long)tails,sizeof(Scratch24));
   fprintf(stderr,"tiles=%llu full=%llu short=%llu retireStops=%llu fallback=%llu zeroGain=%llu runs8=%llu runsShort=%llu immediate=%llu\\n",
     (unsigned long long)fm->tiles,(unsigned long long)fm->full,(unsigned long long)fm->shorts,(unsigned long long)fm->retireStops,(unsigned long long)fm->fallbacks,(unsigned long long)fm->zeroGainFallbacks,(unsigned long long)fm->run8,(unsigned long long)fm->runShort,(unsigned long long)fm->immediate);
   return 0;
 }
'''+s[b:]
s=s.replace('for(double rate:{48000.,96000.})for(int n:{8,24})for(int mask:{0,3})for(int buffer:{128})','for(double rate:{44100.,48000.,96000.})for(int n:{8,24})for(int mask:{0,3})for(int buffer:{64,128,256,512})')
s=s.replace('if((mode=="deep"&&(n!=24||!events))||(mode=="layout"&&n!=24))continue;','''if(mode=="deep"&&(n!=24||!events||buffer!=128||rate==44100.))continue;
   if(mode=="matrix"&&(n!=24||!events))continue;
   if(mode=="layout"&&(n!=24||buffer!=128||rate==44100.))continue;''')
s=s.replace('if(method==3)compact','if(method==4)frameMajor(*s,*fm,f,n,b*buffer*4,buffer*4,events,l.data(),r.data());\n     else if(method==3)compact')
Path('FrameMajorProbe24.cpp').write_text(s)
