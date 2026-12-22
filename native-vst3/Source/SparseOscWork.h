#pragma once
#include "SparseSaw16.h"
#include "SparsePulse16.h"
#include <array>
#include <cstdint>
namespace infinity::experiments {
// Callback-local validity, preallocated resident cache storage. The caller
// flushes canonical phase banks before MIDI/reuse, idle advance and return,
// and before any fallback caused by rate/width/scan/level/warp changes.
template<size_t Notes> struct SparseOscWork {
 std::array<std::array<SparseSaw16,Notes>,2> saw;
 std::array<std::array<SparsePulse16,Notes>,2> pulse;
 std::array<uint32_t,2> active{},blocked{};
 std::array<bool,2> isPulse{};
 uint64_t rendered=0; // diagnostics only, read after processBlock returns
 void begin(std::array<bool,2> shapes) noexcept {active={};blocked={};isPulse=shapes;}
 bool available(size_t osc,size_t voice)const noexcept {return (blocked[osc]&(uint32_t(1)<<voice))==0;}
 void flushOne(size_t osc,size_t voice,double* phase,bool block) noexcept {
  const auto bit=uint32_t(1)<<voice;
  if(active[osc]&bit){
   if(isPulse[osc])pulse[osc][voice].flush(phase);else saw[osc][voice].flush(phase);
   active[osc]&=~bit;if(block)blocked[osc]|=bit;
  }
 }
 template<class Phases> void flushAll(Phases&& phases,bool resetBlock) noexcept {
  for(size_t osc=0;osc<2;++osc)if(active[osc]!=0){
   for(size_t v=0;v<Notes;++v)if(active[osc]&(uint32_t(1)<<v))
    flushOne(osc,v,phases(osc,v),false);
  }
  if(resetBlock)blocked={};
 }
 void render(size_t osc,size_t voice,double* phase,const double* ratios,const float* weights,const float* stereo,
    double rate,float edge,float level,float width,float& raw,float& side) noexcept {
  const auto bit=uint32_t(1)<<voice;
  ++rendered;
  if(isPulse[osc]){
   auto& cache=pulse[osc][voice];
   if(!(active[osc]&bit)){cache.prepare(phase,ratios,weights,stereo);active[osc]|=bit;}
   cache.render(rate,edge,level,width,raw,side);
  }else{
   auto& cache=saw[osc][voice];
   if(!(active[osc]&bit)){cache.prepare(phase,ratios,weights,stereo);active[osc]|=bit;}
   cache.render(rate,edge,level,width,raw,side);
  }
 }
};
}
