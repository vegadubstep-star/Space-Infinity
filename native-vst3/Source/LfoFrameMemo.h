#pragma once
#include <array>
#include <cstring>
namespace infinity {
// Per internal sample, retain only the most recently rendered LFO state
// tuple. Exact equality (including signed zero) proves output and next state
// are the same for simultaneous note starts. Recompute independent states.
// All voices retain their own phase, age and smoothing memory; no shared
// clock, no control-rate approximation, no cross-sample cache or allocation.
struct LfoFrameMemo {
 using D=std::array<double,3>;
 using F=std::array<float,3>;
 using Routes=std::array<float,28>;
 D phaseBefore,ageBefore,phaseAfter,ageAfter;
 F memoryBefore,memoryAfter,values;
 Routes routes;
 bool valid=false;
 static bool same(const D& phase,const D& age,const F& memory,
                  const D& otherPhase,const D& otherAge,const F& otherMemory) noexcept {
  return !std::memcmp(phase.data(),otherPhase.data(),sizeof(D))&&
         !std::memcmp(age.data(),otherAge.data(),sizeof(D))&&
         !std::memcmp(memory.data(),otherMemory.data(),sizeof(F));
 }
 bool restore(D& phase,D& age,F& memory,F& output,Routes& mod) const noexcept {
  if(!valid||!same(phase,age,memory,phaseBefore,ageBefore,memoryBefore))return false;
  phase=phaseAfter;age=ageAfter;memory=memoryAfter;output=values;mod=routes;
  return true;
 }
 void begin(const D& phase,const D& age,const F& memory) noexcept {
  phaseBefore=phase;ageBefore=age;memoryBefore=memory;
 }
 void end(const D& phase,const D& age,const F& memory,const F& output,const Routes& mod) noexcept {
  phaseAfter=phase;ageAfter=age;memoryAfter=memory;values=output;routes=mod;valid=true;
 }
};
}
