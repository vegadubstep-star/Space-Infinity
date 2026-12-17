#pragma once
#include <array>
#include <cmath>
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif
namespace quality {
// 0 preserves the original midpoint shaper. 1, 2 and 4 are actual factors.
inline int latency(int q){return q==4?48:q==2?32:0;}
inline bool valid(int q){return q==0||q==1||q==2||q==4;}
// Odd phase of a 65-tap Blackman half-band FIR. Even phase is a pure delay.
// Normalise each phase to unity so a steady input has no alternating ripple.
inline const auto taps=[]{
 std::array<double,32> h{};double sum=0;
 for(int i=0;i<32;i++){
  double n=2*i-31,x=3.141592653589793*n;
  sum+=h[i]=std::sin(x/2)/x*(.42+.5*std::cos(x/32)+.08*std::cos(x/16));
 }
 for(auto& v:h)v/=sum;
 return h;
}();
struct History{
 // Mirror the circular history so all FIR reads are contiguous. The
 // taps, arithmetic order and latency remain exactly the same.
 double data[128]{};unsigned pos=0;
 void push(double x){pos=(pos-1)&63;data[pos]=data[pos+64]=x;}
 double at(unsigned i)const{return data[pos+(i&63)];}
 double odd()const{
  const double* a=data+pos;
  double y=0;
#if defined(__SSE2__) || defined(_M_X64)
  // Compute two terms at once but add each one in the original order.
  for(unsigned i=0;i<16;i+=2){
   const auto lo=_mm_loadu_pd(a+i),hi=_mm_loadu_pd(a+30-i);
   const auto pair=_mm_mul_pd(_mm_loadu_pd(taps.data()+i),_mm_add_pd(lo,_mm_shuffle_pd(hi,hi,1)));
   y+=_mm_cvtsd_f64(pair);y+=_mm_cvtsd_f64(_mm_unpackhi_pd(pair,pair));
  }
#else
  for(unsigned i=0;i<16;i++)y+=taps[i]*(a[i]+a[31-i]);
#endif
  return y;
 }
};
struct Stage{
 History in,even,odd;
 double older=0,previous=0;
 // Integrate the nonlinear curve across a centred sample interval.
 // Four Gauss-Legendre points follow a local quadratic reconstruction.
 template<class F> double integrate(double x,F f,bool dense=false){
  double centre=previous,slope=.5*(x-older),bend=.5*(x+older)-centre;
  older=previous;previous=x;
  auto pair=[&](double t){double mid=centre+bend*t*t;return f(mid-t*slope)+f(mid+t*slope);};
  // Fold curves can cross several corners inside one sample. Integrate
  // four shorter intervals using the same four-point rule on each.
  if(dense){
   double sum=0;
   for(double c:{.125,.375}){
    sum+=.173927422568727*(pair(c-.107642038949257)+pair(c+.107642038949257));
    sum+=.326072577431273*(pair(c-.042497630448107)+pair(c+.042497630448107));
   }
   return sum*.25;
  }
  return .173927422568727*pair(.430568155797026)+.326072577431273*pair(.169990521792428);
 }
 // Decimate on the odd phase to cancel the one-sample lookahead above.
 template<class F> double filtered(double x,F f,bool dense=false){
  in.push(x);
  even.push(integrate(in.at(16),f,dense));
  odd.push(integrate(in.odd(),f,dense));
  return .5*(odd.at(16)+even.odd());
 }
 template<class F> double run(double x,F f){
  in.push(x);
  even.push(f(in.at(16)));
  double b=f(in.odd());
  double y=.5*(even.at(16)+odd.odd());
  odd.push(b);return y;
 }
};
struct Channel{
 Stage outer,inner;
 History dry,held;
 unsigned silentFrames=0;
 template<class F> double filtered(double x,int q,F f,bool dense=false){
  // These finite FIR histories fully drain after 256 exact-zero host
  // samples. Skip only zero-origin transfers: custom DC-generating
  // waveshapers still run normally. Relative ring positions are irrelevant
  // once every cell and both reconstruction memories are zero.
  if(x==0&&f(0)==0){
   if(silentFrames>=256)return 0;
   ++silentFrames;
  }else silentFrames=0;
  if(q==4)return outer.run(x,[&](double a){return inner.filtered(a,f,dense);});
  return outer.filtered(x,f,dense);
 }
 template<class F> double run(double x,int q,F f){
  silentFrames=0;
  if(q==4)return outer.run(x,[&](double a){return inner.run(a,f);});
  if(q==2)return outer.run(x,f);
  return f(x);
 }
};
}
