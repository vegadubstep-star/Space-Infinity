#include "../Source/PackedTable16.h"
#include "PositiveSaw.h"
#include "UnisonSawAvx2.h"
#include <array>
#include <random>
#include <cstring>
#include <cstdio>
#include <cmath>
int main(){
#if defined(__x86_64__) || defined(_M_X64)
 if(!infinity::sawAvx2Available()){std::puts("AVX2 unavailable");return 0;}
 std::mt19937_64 rng(150915);std::uniform_real_distribution<double> u(0.,1.);
 uint64_t frames=0;
 for(int mode=0;mode<4;++mode){
  alignas(32) double a[8][16],b[8][16];
  double* ptr[8];double pitch[8],ratios[16];float gains[8],width[8],weights[16],stereo[16];
  for(int n=0;n<8;++n){for(int i=0;i<16;++i)a[n][i]=b[n][i]=u(rng);ptr[n]=b[n];}
  for(int i=0;i<16;++i){ratios[i]=.92+.16*u(rng);weights[i]=float(.04+.3*u(rng));stereo[i]=float(2*u(rng)-1.);}
  for(int sample=0;sample<32768;++sample){
   float m[8],s[8],m2[8],s2[8];
   for(int n=0;n<8;++n){
     const double base=mode==0?.0001:mode==1?.002:mode==2?.08:.21;
     pitch[n]=base*(.6+.9*u(rng));gains[n]=float(.05+.6*u(rng));width[n]=float(.05+.95*u(rng));
     m[n]=m2[n]=float((u(rng)-.5)*.2);s[n]=s2[n]=float((u(rng)-.5)*.2);
     infinity::renderPositiveSaw16(a[n],ratios,weights,stereo,pitch[n],1.f,gains[n],width[n],m[n],s[n]);
   }
   infinity::renderPositiveSawNotePacket8(ptr,ratios,weights,stereo,pitch,gains,width,m2,s2);
   if(std::memcmp(m,m2,sizeof m)||std::memcmp(s,s2,sizeof s)||std::memcmp(a,b,sizeof a)){
    std::printf("exact native wrapper core failure mode=%d sample=%d\n",mode,sample);return 1;
   }frames+=8;
  }
 }
 std::printf("%llu exact saw note frames, %llu phase/tap advances, variable pitch/gain and existing raw/side, SIMD transpose canonical per sample\n",(unsigned long long)frames,(unsigned long long)(16*frames));
#else
 std::puts("x64-only core; portable fallback retained");
#endif
 return 0;
}
