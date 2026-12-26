#include "../Source/FigBugInfinityStack.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>
using namespace infinity::rebuild;
int main(){
  std::array<float,9*512> table{};
  for(int m=0;m<9;++m)for(int j=0;j<512;++j)table[m*512+j]=std::sin(2*std::numbers::pi*j/512);
  FigBugParams p; p.voices=8;p.detune=.96f;p.gain=.5f;
  auto plan=figBugPlan(p);double phases[8]{},ref[8]{};
  for(int i=0;i<8;++i)phases[i]=ref[i]=double(i)/8;
  double maxError=0,rmsSide=0;
  for(int n=0;n<144000;++n){
    double rate=220./48000.;double mod=.02*std::sin(n*.00017);
    float mid=0,side=0;const float width=n<48000?1.:n<96000?0.:.6;
    renderInfinityStack(phases,plan.ratio.data(),8,plan,rate,width,1.,{table.data(),nullptr,0},rate*(1+std::abs(mod))*plan.ratio[7],mid,side,mod);
    double l=0,r=0;
    for(int i=0;i<8;++i){ref[i]+=rate*plan.ratio[i]*(1+mod*(2.*i/7-1));ref[i]-=std::floor(ref[i]);double x=ref[i]*512;int j=int(x);double v=table[j]*(1-(x-j))+table[(j+1)&511]*(x-j);double a=plan.left[i],b=plan.right[i];l+=v*((a+b)/2+width*(a-b)/2);r+=v*((a+b)/2-width*(a-b)/2);if(std::abs(phases[i]-ref[i])>1e-11)return 1;}
    maxError=std::max({maxError,std::abs(mid+side-l),std::abs(mid-side-r)});
    if(width==0&&side!=0)return 2;if(width==1)rmsSide+=side*side;
  }
  for(int i=1;i<8;++i)if(!(plan.ratio[i]>plan.ratio[i-1]))return 3;
  if(maxError>1e-6||rmsSide<1)return 4;
  std::printf("PASS: 8 independent phase histories, stereo and zero-width mono, 144000 samples, direct Gin gain/interpolation equation max error %.9g\n",maxError);
}
