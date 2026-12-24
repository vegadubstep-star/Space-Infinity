#include "WarpProbe.h"
#include <cstdlib>
#include <random>
#include <cstring>
#include <cstdio>
int main(){
 setenv("INFINITY_CLEAN_WARP_PROBE","1",1);setenv("INFINITY_CLEAN_WARP_OPT","1",1);warpprobe::prepare(true);
 std::mt19937_64 rng(619);std::uniform_real_distribution<double> u(0,1);
 for(int i=0;i<100000;i++){
  double pa[16],pb[16],rat[16],sp[16];float w[16],st[16];
  for(int j=0;j<16;j++){pa[j]=pb[j]=u(rng);rat[j]=.95+.1*u(rng);sp[j]=u(rng)*2-1;w[j]=u(rng);st[j]=u(rng)*2-1;}
  double rate=std::exp2(-14+10*u(rng)),d=.05*u(rng);
  float a=0,b=0,c=0,e=0,amount=u(rng);
  warpprobe::Packet packet;
  for(int k=0;k<3;k++){
    warpprobe::render(pa,rat,sp,w,st,rate,d,i%2+2,amount,.7f,.8f,a,b);
    warpprobe::render(pb,rat,sp,w,st,rate,d,i%2+2,amount,.7f,.8f,c,e,&packet);
    if(memcmp(pa,pb,sizeof(pa))||memcmp(&a,&c,4)||memcmp(&b,&e,4)){printf("mismatch %d %d\n",i,k);return 1;}
    if(k==1)rate*=1.00001;
  }
 }
 puts("300000 full-stack actual injected WarpProbe packet comparisons exact");
}
