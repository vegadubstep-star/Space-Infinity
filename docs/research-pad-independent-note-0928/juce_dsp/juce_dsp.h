#pragma once
// Standalone double-precision FFT adapter for numerical fixture generation.
// Both test modes share the same immutable float tables. JUCE's native FFT
// rounding is not represented and is to be validated in native CI.
#include <complex>
#include <vector>
#include <cmath>
#include <algorithm>
namespace juce::dsp {
struct FFT {
 int n; explicit FFT(int p):n(1<<p){}
 void transform(std::vector<std::complex<double>>& x,bool inv){
  for(int i=1,j=0;i<n;++i){int bit=n>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j)std::swap(x[i],x[j]);}
  for(int len=2;len<=n;len*=2){
   double ang=(inv?2:-2)*3.14159265358979323846/len;
   std::complex<double> root(std::cos(ang),std::sin(ang));
   for(int i=0;i<n;i+=len){std::complex<double> w=1.;for(int j=0;j<len/2;++j){auto u=x[i+j],v=w*x[i+j+len/2];x[i+j]=u+v;x[i+j+len/2]=u-v;w*=root;}}
  }
  if(inv)for(auto& a:x)a/=n;
 }
 void performRealOnlyForwardTransform(float* p){
  std::vector<std::complex<double>> x(n);for(int i=0;i<n;++i)x[i]=p[i];transform(x,false);for(int i=0;i<n;++i){p[2*i]=float(x[i].real());p[2*i+1]=float(x[i].imag());}
 }
 void performRealOnlyInverseTransform(float* p){
  std::vector<std::complex<double>> x(n);for(int i=0;i<=n/2;++i)x[i]={p[2*i],p[2*i+1]};for(int i=n/2+1;i<n;++i)x[i]=std::conj(x[n-i]);transform(x,true);for(int i=0;i<n;++i)p[i]=float(x[i].real());
 }
};
}
