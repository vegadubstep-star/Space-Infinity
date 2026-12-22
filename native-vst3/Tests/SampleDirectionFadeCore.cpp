#include "SampleDirectionFade.h"
#include <cmath>
#include <iostream>
#include <algorithm>
int main(){
 for(double rate:{44100.,48000.,96000.,176400.,192000.,384000.}){
  infinity::SampleDirectionFade f;
  float m=.47f,s=-.21f;f.process(m,s);f.begin(rate);
  const auto n=f.length;
  float prior=m;
  for(int i=0;i<n;++i){
   m=-.31f;s=.52f;f.process(m,s);
   if(i==0&&(m!=.47f||s!=-.21f)){std::cerr<<"first discontinuity\n";return 1;}
   if(m>prior||!std::isfinite(m)||!std::isfinite(s)){std::cerr<<"monotonic\n";return 1;}
   prior=m;
   if(i==n/2){const float before=m,side=s;f.begin(rate);m=.6f;s=-.5f;f.process(m,s);if(m!=before||s!=side)return 2;f.begin(rate);prior=m;}
  }
  // Independent bypass and completion preserve the original signal.
  f.resetFade();m=-.64f;s=.14f;f.process(m,s);if(m!=-.64f||s!=.14f)return 3;
 }
 std::cout<<"sample-only reversal ramp: first sample continuity, reset/repeated reversal and rate invariance\n";
}
