#include "SeamCurve20.h"
#include <cstdio>
#include <cmath>
using infinity::sampleread::c20::curve;
int main(){
 unsigned long checks=0;
 for(int mode=0;mode<8;++mode){
  if(curve(0,mode)!=0.f||curve(1,mode)!=1.f)return 1;
  float last=0;double symmetry=0;
  for(int i=0;i<=1000000;++i){
   const double t=i/1000000.;
   const float v=curve(t,mode);
   if(!std::isfinite(v)||v<0||v>1||v<last)return 2;
   last=v; symmetry=std::max(symmetry,std::abs(double(v)+curve(1-t,mode)-1.));
   ++checks;
  }
  if(symmetry>1.5e-7)return 3;
  printf("mode=%d: monotone [0,1], exact endpoints; max symmetry error %.9g\n",mode,symmetry);
 }
 printf("%lu sampled range/monotonicity/symmetry checks\n",checks);
}
