#include <array>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <random>
#include <limits>
#include <cstring>
namespace infinity {void tableGuardedLodTest(const double*,float*) noexcept;}
float reference(double q) { double x=q*1024.;return x<=1.?0.f:x>=256.?8.f:float(std::log2(x));}
int main(){
 if(!__builtin_cpu_supports("avx2")) return 77;
 std::mt19937_64 g(983722);
 std::uniform_real_distribution<double> u(0,1);
 uint64_t count=0, failures=0; 
 auto test=[&](const double* x){
  float y[4];infinity::tableGuardedLodTest(x,y);
  for(int i=0;i<4;++i){
   auto ref=reference(x[i]);++count;
   if(y[i]!=ref){if(failures<10)printf("mismatch %.17g %.9g %.9g\n",x[i],ref,y[i]);++failures;}
  }
 };
 for(int k=0;k<1500000;++k){
  double x[4];
  for(auto& q:x) q=std::exp2(-60+65*u(g))/1024.;
  test(x);
 }
 // Sample rounding midpoint of every log magnitude region across the
 // float exponent range relevant to positive binary64 bandwidth > 1.
 for(int e=-52;e<3;++e){
  for(int k=0;k<30000;++k){
   const float a=std::ldexp(float(1.+u(g)),e),b=std::nextafter(a,INFINITY);
   const long double mid=(static_cast<long double>(a)+b)*.5L;
   double q=static_cast<double>(std::exp2(mid))/1024.;
   double x[4]={std::nextafter(q,-INFINITY),q,std::nextafter(q,INFINITY),std::nextafter(std::nextafter(q,INFINITY),INFINITY)};
   test(x);
  }
 }
 for(int e=-53;e<=9;++e){
  double q=std::exp2(double(e))/1024.;
  double x[4]={std::nextafter(q,-INFINITY),q,std::nextafter(q,INFINITY),std::nextafter(std::nextafter(q,INFINITY),INFINITY)};
  test(x);
 }
 for(int k=0;k<10000;++k){
  // exact endpoints including subnormals, powers and nextafter.
  double q=std::nextafter(1./1024.,INFINITY);
  for(int j=0;j<k%31;++j)q=std::nextafter(q,INFINITY);
  double x[4]={q,1./1024.,0.,std::numeric_limits<double>::denorm_min()};test(x);
 }
 printf("lod_comparisons,%llu,mismatches,%llu\n",(unsigned long long)count,(unsigned long long)failures);return failures?1:0;
}

