#pragma once
#include <array>
#include <cstddef>
namespace infinity::c19 {
// Dynamic routing targets are direct indices of movingModulation.
// Filter time, curves, and sustain do not depend on these amp duration
// destinations; sustain and curves remain passed at audio rate.
constexpr bool durationTarget(std::size_t target) noexcept {
 return target==4||target==9||target==15;
}
template<class Routes,class Counts,class Enabled>
bool durationModulates(const Routes& routes,const Counts& counts,const Enabled& lfoEnabled) noexcept {
 for(std::size_t source=0;source<4;++source){
  if(source<3&&!lfoEnabled[source])continue;
  for(std::size_t i=0;i<counts[source];++i)if(durationTarget(routes[source][i].target))return true;
 }
 return false;
}
}
