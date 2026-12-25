#include "AggregateBank.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <algorithm>
int main(){
 auto b=std::make_unique<warpstudy::AggregateBank>();
 puts("rate,note,mode,motion,zero_reset_relative_db,known_pending_relative_db,first8_max_error,last24_max_error");
 for(int rate:{48000,96000})for(int note:{48,72,96})for(int mode:{2,3})for(int motion:{0,101}){
 b->prepare(true,true,true); b->direct=true;
 float w[16],st[16];double ph[16],rat[16],sp[16];
 for(int k=0;k<16;++k){w[k]=.05f+.01f*(k%5);st[k]=(k%2?-1.f:1.f)*(.25f+.04f*(k%7));ph[k]=.059*k;rat[k]=std::exp2((k-7.5)*.003);sp[k]=(k-7.5)/7.5;}
 b->configureGeometry(0,16,w,st);
 auto render=[&](int i){float m=0,s=0;b->advance();b->render(0,0,1,ph,rat,sp,440*std::exp2((note-69.)/12)/rate,.01,mode,motion?float(.5+.4*std::sin(i*6.283185307179586*motion/rate)):.72f,.7f,.8f,m,s);return std::array<float,2>{m,s};};
 for(int i=0;i<1000;++i)render(i);
 auto& z=b->states[0][0];std::array<std::array<float,2>,32> q{};
 for(int i=0;i<32;++i){auto n=z.n-32+i;auto r=aggregate::Stack::wrap(n);auto p=size_t(n)&63;
 q[i]={(z.stack.raw[0][r]+z.stack.cor[0][r])*z.gain[p],(z.stack.raw[1][r]+z.stack.cor[1][r])*z.gain[p]*z.width[p]};}
 double ref=0,err=0,first=0,last=0;
 for(int i=0;i<32;++i){auto x=render(1000+i);for(int k=0;k<2;++k){double d=x[k]-q[i][k];err+=d*d;ref+=double(x[k])*x[k];(i<8?first:last)=std::max(i<8?first:last,std::abs(d));}}
 if(first>1e-6||!std::isfinite(err)||ref<=0)std::abort();
 printf("%d,%d,%d,%d,0,%.6f,%.9g,%.9g\n",rate,note,mode,motion,10*std::log10(std::max(err/ref,1e-30)),first,last);
 }
}
