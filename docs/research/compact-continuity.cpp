#include "CompactNativeMip.h"
#include <random>
#include <cassert>
#include <iostream>
#include <vector>
using namespace infinity::compactmip;
int main(){
 std::vector<float> frames(17*layout.stride);
 for(int f=0;f<17;++f)for(int j=0;j<16;++j){
  float src[512];
  for(int i=0;i<512;++i)src[i]=float(.8*std::sin(i*6.283185307179586/512+f*.02)+.1*std::sin(i*6.283185307179586/512*2));
  fill(frames.data()+f*layout.stride+layout.offsets[j],src,layout.lengths[j]);
 }
 std::mt19937 rng(928);std::uniform_real_distribution<double>d(0,1);
 float worst=0;
 for(int i=0;i<100000;++i){
  double phase=d(rng),step=d(rng)*.4999;float scan=float(d(rng));
  float a=frameSample(frames.data(),phase,step,scan);
  assert(std::isfinite(a));
  float b=frameSample(frames.data(),phase+1,step,scan);
  worst=std::max(worst,std::abs(a-b));
  assert(std::abs(a-b)<2.e-6f);
 }
 for(int k=1;k<16;++k)for(int i=0;i<1000;++i){
  double phase=d(rng),step=d(rng)*.499;float scan=float(k)/16;
  float a=frameSample(frames.data(),phase,step,scan-1.e-6f),b=frameSample(frames.data(),phase,step,scan+1.e-6f);
  assert(std::abs(a-b)<2.e-6f);
 }
 assert(frameSample(frames.data(),.25,.5,1)==0);
 std::cout<<"100000 phase-wrap and 15000 frame-transition checks, max wrapped error "<<worst<<", stride "<<layout.stride<<" frames bytes "<<17*16*layout.stride*sizeof(float)<<"\n";
}
