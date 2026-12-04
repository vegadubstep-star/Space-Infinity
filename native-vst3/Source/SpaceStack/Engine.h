#pragma once
#include <complex>
#include <atomic>
#include <vector>
#include <array>
#include <algorithm>
#include <cmath>
namespace impulse {
using Z=std::complex<float>;
using V=std::vector<float>;
// Finite audio and IR bins use ordinary complex products. Explicit components
// let the compiler vectorise adjacent bins without global fast-math.
inline Z product(Z a,Z b){
 return {a.real()*b.real()-a.imag()*b.imag(),a.real()*b.imag()+a.imag()*b.real()};
}
template<class A> void fft(A& a,bool inv,const Z* roots=nullptr,const std::atomic<bool>* stop=nullptr){
 int n=int(a.size());
 for(int i=1,j=0;i<n;i++){if(stop&&!(i&16383)&&stop->load())return;int b=n>>1;while(j&b){j^=b;b>>=1;}j|=b;if(i<j)std::swap(a[i],a[j]);}
 for(int d=1;d<n;d*=2){double t=(inv?1:-1)*3.141592653589793/d;
 for(int k=0;k<d;k++){if(stop&&!(k&1023)&&stop->load())return;Z w=roots?(inv?std::conj(roots[k*(n/(2*d))]):roots[k*(n/(2*d))]):Z(float(std::cos(t*k)),float(std::sin(t*k)));
 for(int i=k;i<n;i+=2*d){if(stop&&!(i&16383)&&stop->load())return;Z x=a[i],y=product(w,a[i+d]);a[i]=x+y;a[i+d]=x-y;}}}
 if(inv)for(auto& z:a)z/=float(n);
}
inline void minimum(V& a,const std::atomic<bool>* stop=nullptr){
 size_t n=2;while(n<4*a.size())n*=2;
 std::vector<Z> z(n);std::copy(a.begin(),a.end(),z.begin());fft(z,false,nullptr,stop);if(stop&&stop->load())return;
 for(size_t i=0;i<n;i++){if(stop&&!(i&4095)&&stop->load())return;z[i]=std::log(std::max(1e-8f,std::abs(z[i])));}
 fft(z,true,nullptr,stop);if(stop&&stop->load())return;for(size_t i=1;i<n/2;i++)z[i]*=2.f;
 std::fill(z.begin()+n/2+1,z.end(),Z{});fft(z,false,nullptr,stop);if(stop&&stop->load())return;
 for(size_t i=0;i<n;i++){if(stop&&!(i&4095)&&stop->load())return;z[i]=std::exp(z[i]);}fft(z,true,nullptr,stop);if(stop&&stop->load())return;
 for(size_t i=0;i<a.size();i++)a[i]=z[i].real();
}
// Resample filter coefficients rather than playback audio. Each source tap
// distributes its weight over destination taps. Normalising at the boundaries
// preserves DC gain even for an impulse at sample zero.
inline V resampleIR(const V& x,double ratio,const std::atomic<bool>* stop=nullptr){
 if(ratio==1)return x;
 int n=std::max(1,int(std::round(x.size()*ratio)));V out(n);
 double scale=std::max(1.,ratio),radius=16*scale;
 std::vector<double> weights(size_t(std::ceil(2*radius))+2);
 for(size_t i=0;i<x.size();++i){if(stop&&!(i&1023)&&stop->load())return {};
  if(x[i]==0)continue;
  double centre=i*ratio;
  int lo=std::max(0,int(std::ceil(centre-radius))),hi=std::min(n-1,int(centre+radius));
  double sum=0;
  for(int j=lo;j<=hi;j++){
   double a=3.141592653589793*(j-centre)/scale;
   sum+=weights[j-lo]=(std::abs(a)<1e-10?1.:std::sin(a)/a)*(.5+.5*std::cos(a/16));
  }
  if(std::abs(sum)<1e-12)continue;
  double gain=x[i]/sum;
  for(int j=lo;j<=hi;j++)out[j]+=float(gain*weights[j-lo]);
 }
 return out;
}
inline V shape(const V& x,double ratio,double sr,double tone,bool phase,double attack,double decay,double damp,const std::atomic<bool>* stop=nullptr){
 int n=std::max(1,int(std::round(x.size()*ratio)));V y(n);
 double cutoff=std::min(1.,ratio),lp=0,k=1-std::exp(-6283./sr);
 for(int i=0;i<n;i++){if(stop&&!(i&1023)&&stop->load())return {};
 double t=i/ratio,s=0,w=0;
 if(ratio==1)s=x[i],w=1;
 else for(int j=int(t)-16;j<=int(t)+16;j++){double d=t-j;if(std::abs(d)>=16)continue;
 double p=3.141592653589793*d*cutoff,b=(std::abs(p)<1e-10?1.:std::sin(p)/p)*(.5+.5*std::cos(.19634954084936*d));w+=b;if(j>=0&&j<int(x.size()))s+=x[j]*b;}
 s/=w;lp+=k*(s-lp);y[i]=float(lp*std::pow(2.,-tone)+(s-lp)*std::pow(2.,tone));
 }
 if(phase)minimum(y,stop);if(stop&&stop->load())return {};
 lp=0;for(int i=0;i<n;i++){if(stop&&!(i&4095)&&stop->load())return {};double t=i/sr,u=double(i)/n;lp+=k*(y[i]-lp);
 y[i]=float((lp+(y[i]-lp)*std::exp(-18*damp*u))*std::exp(-12*(1-decay)*u)*(attack>0?std::min(1.,t/attack):1.));}
 return y;
}
template<int B> struct Tier{
 using Block=std::array<Z,2*B>;struct Half{
  std::array<float,B+1> re{},im{};
  void read(const Block& b){
   for(int k=0;k<=B;k++){re[k]=b[k].real();im[k]=b[k].imag();}
  }
 };
 Half bins{};
 std::vector<Half> h,history;Block input{},sum{};std::array<float,B> out{},tail{};int head=0,i=0;
 // Prepare the permutation and contiguous stage coefficients off the audio thread.
 struct Plan{
  std::array<int,2*B> reverse{};
  std::array<Z,2*B> forward{},inverse{};
  Plan(){
   for(int i=1;i<2*B;i++)reverse[i]=(reverse[i/2]>>1)+(i%2)*B;
   for(int d=1;d<2*B;d*=2)for(int k=0;k<d;k++){
    double t=-3.141592653589793*k/d;
    forward[d+k]=Z(float(std::cos(t)),float(std::sin(t)));
    inverse[d+k]=std::conj(forward[d+k]);
   }
  }
  void run(Block& a,bool inv)const{
   for(int i=1;i<2*B;i++)if(i<reverse[i])std::swap(a[i],a[reverse[i]]);
   const auto& w=inv?inverse:forward;
   for(int d=1;d<2*B;d*=2)for(int base=0;base<2*B;base+=2*d)
    for(int k=0;k<d;k++){
     int i=base+k;Z x=a[i],y=product(w[d+k],a[i+d]);
     a[i]=x+y;a[i+d]=x-y;
    }
   if(inv)for(auto& z:a)z*=1.f/(2*B);
  }
 };
 const Plan* plan=[](){static const Plan p;return &p;}();
 explicit Tier(const V& v):h((v.size()+B-1)/B),history(h.size()){
  for(size_t n=0;n<h.size();n++){Block b{};for(int j=0;j<B&&n*B+j<v.size();j++)b[j]=v[n*B+j];plan->run(b,false);h[n].read(b);}
 }
 float tick(float x){
  if(h.empty())return 0;
  float y=out[i];input[i]=x;input[i+B]=0;
  // Only partition zero depends on the incoming block. Spread the older
  // products over its first three quarters, leaving room for both FFTs.
  auto accumulate=[&](int part){
   int j=head-part;if(j<0)j+=int(h.size());
   auto& z=history[j];auto& f=h[part];
   // Separate real and imaginary lanes so the compiler can process adjacent bins together.
   for(int k=0;k<=B;k++){
    bins.re[k]+=z.re[k]*f.re[k]-z.im[k]*f.im[k];
    bins.im[k]+=z.re[k]*f.im[k]+z.im[k]*f.re[k];
   }
  };
  if(i==0){bins.re.fill(0);bins.im.fill(0);}
  if constexpr(B==512){
   constexpr int groups=24;
   if(i<384&&i%16==0){
    int group=i/16,n=int(h.size())-1;
    for(int part=1+group*n/groups;part<1+(group+1)*n/groups;part++)accumulate(part);
   }
  }
  if(++i==B){i=0;plan->run(input,false);history[head].read(input);
   accumulate(0);
   if constexpr(B!=512)for(int part=1;part<int(h.size());part++)accumulate(part);
   for(int k=0;k<=B;k++)sum[k]=Z(bins.re[k],bins.im[k]);
   for(int k=1;k<B;k++)sum[2*B-k]=std::conj(sum[k]);plan->run(sum,true);
   for(int k=0;k<B;k++){out[k]=sum[k].real()+tail[k];tail[k]=sum[k+B].real();}
   head=(head+1)%int(h.size());}
  return y;
 }
};
struct FIR{
 Tier<128> front;Tier<512> late;std::array<float,128> align{};int pos=0;
 explicit FIR(const V& v):front(V(v.begin(),v.begin()+std::min<size_t>(512,v.size()))),late(V(v.begin()+std::min<size_t>(512,v.size()),v.end())){}
 float tick(float x){float y=front.tick(x)+align[pos];align[pos]=late.tick(x);pos=(pos+1)%128;return y;}
};
}
