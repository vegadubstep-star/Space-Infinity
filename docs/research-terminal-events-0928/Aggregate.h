#pragma once
#include "WarpOpt.h"
#include "AggregateStorage.h"
#include <cassert>
#include <cstdint>
#include <immintrin.h>
namespace aggregate {

struct alignas(32) Tables{
 // Direct step/ramp and residual relative to first-order-hold raw
 // interpolation, linear fractional event phase rows.
 alignas(32) float direct[2][Q+1][W]{},foh[2][Q+1][W]{},g[FIR]{};
 Tables(const infinity::nativeedge::StepTable&t,const warpstudy::Ramp&r){
  auto ramp=[&](double x){return r.at(std::abs(x),R,Q);};
  for(int j=0;j<=Q;++j)for(int i=0;i<W;++i){
   const double f=j/double(Q),k=K+i,d=k-f;
   const float e=(d>0||(d==0&&j!=0)?1.f:-1.f)*t.at(std::abs(d));
   const float a=ramp(d),b=ramp(k),c=ramp(k-1);
   direct[0][j][i]=e;direct[1][j][i]=a;
   foh[0][j][i]=e-(b-c);foh[1][j][i]=a-float(1-f)*b-float(f)*c;
  }
  for(int i=0;i<FIR;++i){int k=FK+i;g[i]=(k==0?1.f:0.f)+ramp(k+1)-2*ramp(k)+ramp(k-1);}
 }
};
 template<bool FOH,bool Count,bool HasJump> inline void Stack::event(const Tables&t,int64_t n,double f,float J,float D,float weight,float side){
  assert(f>0&&f<=1);
  const double x=f*Q;const int j=(std::min)(Q-1,int(x));const float v=float(x-j);
  const auto& tab=FOH?t.foh:t.direct;
  const int dest=wrap(n-1+K);
  const auto frac=_mm256_set1_ps(v),jump=_mm256_set1_ps(J),slope=_mm256_set1_ps(D),m=_mm256_set1_ps(weight),s=_mm256_set1_ps(side);
  for(int begin=0;begin<W;){
   const int base=(dest+begin)&(N-1),end=(std::min)(W,begin+N-base);
   int i=begin;
   for(;i+8<=end;i+=8){
    auto r=_mm256_loadu_ps(tab[1][j]+i),r1=_mm256_loadu_ps(tab[1][j+1]+i);
    auto y=_mm256_mul_ps(slope,_mm256_add_ps(r,_mm256_mul_ps(frac,_mm256_sub_ps(r1,r))));
    if constexpr(HasJump){
      auto e=_mm256_loadu_ps(tab[0][j]+i),e1=_mm256_loadu_ps(tab[0][j+1]+i);
      y=_mm256_add_ps(_mm256_mul_ps(jump,_mm256_add_ps(e,_mm256_mul_ps(frac,_mm256_sub_ps(e1,e)))),y);
    }
    const int off=base+i-begin;
    _mm256_storeu_ps(cor[0]+off,_mm256_add_ps(_mm256_loadu_ps(cor[0]+off),_mm256_mul_ps(m,y)));
    _mm256_storeu_ps(cor[1]+off,_mm256_add_ps(_mm256_loadu_ps(cor[1]+off),_mm256_mul_ps(s,y)));
   }
   for(;i<end;++i){float b=tab[1][j][i];float y=D*(b+v*(tab[1][j+1][i]-b));
    if constexpr(HasJump){float a=tab[0][j][i];y=J*(a+v*(tab[0][j+1][i]-a))+y;}
    cor[0][base+i-begin]+=weight*y;cor[1][base+i-begin]+=side*y;
   }
   begin=end;
  }
 }
 inline double Stack::rawSample(const warpstudy::Shape&s,double p){return p<s.split?s.A*p-1:s.A*s.split+s.B*(p-s.split)-1;}
 template<bool FOH,bool Count> inline std::array<float,2> Stack::tick(const Tables&t,int64_t n,const double*steps,const float*w,const float*st,int mode,float prev,float amount){
  const auto shape=warpstudy::Shape::prepare(mode,amount),last=warpstudy::Shape::prepare(mode,prev);
  const double ds=shape.split-last.split;
  auto midV=_mm_setzero_ps(),sideV=_mm_setzero_ps();
  for(int i=0;i<16;i+=4){
   const auto a=_mm256_load_pd(phase+i),step=_mm256_loadu_pd(steps+i),end=_mm256_add_pd(a,step),one=_mm256_set1_pd(1.);
   const auto crossed=_mm256_cmp_pd(end,one,_CMP_GE_OQ);
   const auto p=_mm256_sub_pd(end,_mm256_and_pd(crossed,one));
   const auto q=_mm256_sub_pd(p,_mm256_set1_pd(shape.split));
   const auto rawv=_mm256_blendv_pd(_mm256_sub_pd(_mm256_add_pd(_mm256_set1_pd(shape.A*shape.split),_mm256_mul_pd(_mm256_set1_pd(shape.B),q)),one),_mm256_sub_pd(_mm256_mul_pd(_mm256_set1_pd(shape.A),p),one),_mm256_cmp_pd(q,_mm256_setzero_pd(),_CMP_LT_OQ));
   alignas(32) double old[4];_mm256_store_pd(phase+i,p);
   const auto x=_mm_mul_ps(_mm256_cvtpd_ps(rawv),_mm_loadu_ps(w+i));
   midV=_mm_add_ps(midV,x);sideV=_mm_add_ps(sideV,_mm_mul_ps(x,_mm_loadu_ps(st+i)));
   const auto d0=_mm256_sub_pd(a,_mm256_set1_pd(last.split)),d1=_mm256_sub_pd(end,_mm256_set1_pd(shape.split));
   // d0 in (-1,1), d1 in (-1,1).5; possible split crossings at 0 or1.
   const auto z=_mm256_setzero_pd();
   auto up=[&](auto b){return _mm256_and_pd(_mm256_cmp_pd(d0,b,_CMP_LT_OQ),_mm256_cmp_pd(d1,b,_CMP_GE_OQ));};
   auto down=[&](auto b){return _mm256_and_pd(_mm256_cmp_pd(d0,b,_CMP_GT_OQ),_mm256_cmp_pd(d1,b,_CMP_LE_OQ));};
   int wrapMask=_mm256_movemask_pd(crossed),up0=_mm256_movemask_pd(up(z)),down0=_mm256_movemask_pd(down(z)),up1=_mm256_movemask_pd(up(one)),down1=_mm256_movemask_pd(down(one));
   const int events=wrapMask|up0|down0|up1|down1;
   if(!events)continue;
   _mm256_store_pd(old,a);
   for(int k=0;k<4;++k){
    const int v=i+k,bit=1<<k;if(!(events&bit))continue;
    float weight=w[v],sd=weight*st[v];
    const double stepv=steps[v];
    if(wrapMask&bit){
      const double f=(1-old[k])/stepv;
      // Clip floating point endpoint noise only, never remove a crossing.
      const double fc=(std::min)(1.,f);
      const auto at=warpstudy::Shape::prepare(mode,double(prev)+(double(amount)-prev)*fc);
      event<FOH,Count,true>(t,n,fc,-2.f,float((at.A-at.B)*stepv),weight,sd);if constexpr(Count)++wraps;
    }
    if((up0|down0|up1|down1)&bit){
      auto splitEvent=[&](int target,int direction){
       const double f=(target-(old[k]-last.split))/(stepv-ds);
       const double fc=(std::min)(1.,f);
       const auto at=warpstudy::Shape::prepare(mode,double(prev)+(double(amount)-prev)*fc);
       event<FOH,Count,false>(t,n,fc,0.f,float(direction*(at.B-at.A)*(stepv-ds)),weight,sd);
       if constexpr(Count){++splits;if(direction<0)++backwards;}
      };
      if(up0&bit)splitEvent(0,1);if(down0&bit)splitEvent(0,-1);
      if(up1&bit)splitEvent(1,1);if(down1&bit)splitEvent(1,-1);
    }
   }
  }
  const auto mids=_mm_hadd_ps(midV,midV),sides=_mm_hadd_ps(sideV,sideV);
  const float mid=_mm_cvtss_f32(_mm_hadd_ps(mids,mids)),side=_mm_cvtss_f32(_mm_hadd_ps(sides,sides));
  const int p=wrap(n),r=wrap(n-delay);raw[0][p]=raw[0][p+N]=mid;raw[1][p]=raw[1][p+N]=side;
  std::array<float,2> out{};
  for(int c=0;c<2;++c){
   float v=raw[c][r];
   if constexpr(FOH){
    auto acc=_mm256_setzero_ps();const int start=wrap(n-delay+FK);
    for(int i=0;i<FIR;i+=8)acc=_mm256_add_ps(acc,_mm256_mul_ps(_mm256_load_ps(t.g+i),_mm256_loadu_ps(raw[c]+start+i)));
    const auto h=_mm_add_ps(_mm256_castps256_ps128(acc),_mm256_extractf128_ps(acc,1));const auto hh=_mm_hadd_ps(h,h);v=_mm_cvtss_f32(_mm_hadd_ps(hh,hh));
   }
   out[c]=v+cor[c][r];cor[c][r]=0;
  }
  return out;
 }
 // Exact event-only terminal continuation with fixed rate and shape.
 // Same chronological order (frame, tap, wrap, split0, split1).
 inline void Stack::terminalEventFrame(const Tables&t,int64_t n,const double*steps,const float*w,const float*st,int mode,float amount){
  const auto shape=warpstudy::Shape::prepare(mode,amount);
  for(int i=0;i<16;i+=4){
   const auto a=_mm256_load_pd(phase+i),step=_mm256_loadu_pd(steps+i),end=_mm256_add_pd(a,step),one=_mm256_set1_pd(1.);
   const auto crossed=_mm256_cmp_pd(end,one,_CMP_GE_OQ);
   const auto p=_mm256_sub_pd(end,_mm256_and_pd(crossed,one));
   _mm256_store_pd(phase+i,p);
   const auto d0=_mm256_sub_pd(a,_mm256_set1_pd(shape.split)),d1=_mm256_sub_pd(end,_mm256_set1_pd(shape.split));
   const auto z=_mm256_setzero_pd();
   auto up=[&](auto b){return _mm256_and_pd(_mm256_cmp_pd(d0,b,_CMP_LT_OQ),_mm256_cmp_pd(d1,b,_CMP_GE_OQ));};
   const int wrapMask=_mm256_movemask_pd(crossed),up0=_mm256_movemask_pd(up(z)),up1=wrapMask?_mm256_movemask_pd(up(one)):0;
   const int mask=wrapMask|up0|up1;
   if(!mask)continue;
   alignas(32) double old[4];_mm256_store_pd(old,a);
   for(int k=0;k<4;++k){
    const int v=i+k,bit=1<<k;if(!(mask&bit))continue;
    const float weight=w[v],sd=weight*st[v];const double stepv=steps[v];
    if(wrapMask&bit){const double fc=(std::min)(1.,(1-old[k])/stepv);
      event<false,false,true>(t,n,fc,-2.f,float((shape.A-shape.B)*stepv),weight,sd);}
    auto splitEvent=[&](int target){
      const double fc=(std::min)(1.,(target-(old[k]-shape.split))/stepv);
      event<false,false,false>(t,n,fc,0.f,float((shape.B-shape.A)*stepv),weight,sd);
    };
    if(up0&bit)splitEvent(0);if(up1&bit)splitEvent(1);
   }
  }
 }

}
