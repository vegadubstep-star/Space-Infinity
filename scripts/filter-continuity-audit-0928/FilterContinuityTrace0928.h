#pragma once
// DIAGNOSTIC ONLY - does not change or smooth the actual DSP outputs.
#include <array>
#include <algorithm>
#include <cstdint>
#include <cmath>
namespace filteraudit0928 {
struct Point {
 uint64_t age=0,generation=0;int slot=0,note=0,mode=0,stage=0;bool released=false,shared=false;
 float target=0,smooth=0,base=0,env=0,mod=0,amount=0,amp=0,res=0;
};
struct Event {Point before{},after{};float ratio=0;};
struct Lane {Point last{};bool valid=false;float priorIn=0,priorOut=0,priorBypass=0;uint64_t audioGeneration=0;bool audioValid=false;};
struct Trace {
 std::array<Lane,32> lanes{};
 uint64_t age=0,visits=0,sameGeneration=0,newGeneration=0,invalid=0,positiveTarget025=0,positiveTarget10=0,positiveSmooth025=0,positiveSmooth10=0,staticVisits=0,sharedVisits=0;
 float maxTarget=0,maxSmooth=0,maxStaticTarget=0,maxInputStep=0,maxPrimaryStep=0,maxBypassStep=0;
 Event targetEvent{},smoothEvent{};
 void tick() noexcept {++age;}
 void observe(int slot,uint64_t generation,int note,int mode,int stage,bool released,bool shared,float target,float smooth,float base,float env,float mod,float amount,float amp,float res) noexcept {
  ++visits;sharedVisits+=shared;
  if(slot<0||slot>=int(lanes.size())||!std::isfinite(target)||!std::isfinite(smooth)||!std::isfinite(base)||target<=0||smooth<=0){++invalid;return;}
  Point p{age,generation,slot,note,mode,stage,released,shared,target,smooth,base,env,mod,amount,amp,res};
  auto& lane=lanes[size_t(slot)];
  if(lane.valid&&lane.last.generation==generation&&lane.last.age+1==age){
   ++sameGeneration;
   const float tr=(p.target-lane.last.target)/lane.last.target,sr=(p.smooth-lane.last.smooth)/lane.last.smooth;
   if(tr>maxTarget){maxTarget=tr;targetEvent={lane.last,p,tr};}
   if(sr>maxSmooth){maxSmooth=sr;smoothEvent={lane.last,p,sr};}
   positiveTarget025+=tr>.025f;positiveTarget10+=tr>.1f;positiveSmooth025+=sr>.025f;positiveSmooth10+=sr>.1f;
   if(age>staticAfter){++staticVisits;maxStaticTarget=std::max(maxStaticTarget,std::abs(tr));}
  }else ++newGeneration;
  lane.last=p;lane.valid=true;
 }
 uint64_t staticAfter=0;
 void audio(int slot,uint64_t generation,float in,float out,float bypass)noexcept {
  if(slot<0||slot>=int(lanes.size())||!std::isfinite(in)||!std::isfinite(out)||!std::isfinite(bypass)){++invalid;return;}
  auto& a=lanes[size_t(slot)];
  if(a.audioValid&&a.audioGeneration==generation){maxInputStep=std::max(maxInputStep,std::abs(in-a.priorIn));maxPrimaryStep=std::max(maxPrimaryStep,std::abs(out-a.priorOut));maxBypassStep=std::max(maxBypassStep,std::abs(bypass-a.priorBypass));}
  a.priorIn=in;a.priorOut=out;a.priorBypass=bypass;a.audioGeneration=generation;a.audioValid=true;
 }
};
inline thread_local Trace* trace=nullptr;
struct Scope{explicit Scope(Trace& t){trace=&t;}~Scope(){trace=nullptr;}};
}
