#pragma once
#include "NativeEdgeQuality.h"
#include <immintrin.h>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <cassert>
namespace pmring {
constexpr int R=24, fracN=256, N=128, delay=R+2;
using Base=infinity::nativeedge::StepTable;
// Rows include the one-sided limits at 0 and 1. Interior fractional
// interpolation is exactly the same piecewise-linear response mathematically.
struct alignas(32) Polyphase {
    alignas(32) float row[fracN+1][2*R]{};
    explicit Polyphase(const Base& base){
        assert(base.radius==R && base.points==R*fracN);
        for(int j=0;j<=fracN;++j)for(int k=0;k<2*R;++k){
            const int d=(k-R+1)*fracN-j;
            const int sign=d==0?(j==0?-1:1):(d>0?1:-1);
            row[j][k]=-2.f*sign*base.data()[std::min(std::abs(d),base.points)];
        }
    }
};
struct Ring {
    std::array<float,N> correction{};
    std::array<float,N> raw{};
    static int wrap(int64_t p){return int(uint64_t(p)&(N-1));}
    // No event can touch an already published output: the current host
    // interval is (n-1,n], earliest affected n-24, published n-26.
    void scalar(const Base& base,int64_t start,double f,int sign){
        for(int k=0;k<2*R;++k){
            const double d=k-R+1-f;
            if(d==0.){
                // Raw phase at an exactly integer phase is represented at -1.
                // Smooth step crossing value at equality is its half-jump.
                correction[wrap(start+k-R+1)]+=1.f;
            }else {
                const double x=std::abs(d)*fracN;
                if(x>=base.points)continue;
                const int i=int(x);
                const float y=base.data()[i]+float(x-i)*(base.data()[i+1]-base.data()[i]);
                correction[wrap(start+k-R+1)]+=-2.f*float(sign)*(d>0?1.f:-1.f)*y;
            }
        }
    }
    void packed(const Polyphase&t,int64_t start,double f,int sign){
        assert(f>=0.&&f<1.);
        if(f==0.){
            const int p=wrap(start-R+1);
            for(int k=0;k<2*R;++k)correction[(p+k)&(N-1)]+=k==R-1?1.f:float(sign)*t.row[0][k];
            return;
        }
        const double x=f*fracN;
        const int j=std::min(fracN-1,int(x));
        const float v=float(x-j);
        const auto mix=_mm256_set1_ps(v),sgn=_mm256_set1_ps(float(sign));
        const int p=wrap(start-R+1);
        // Split wrap at most once. Use unaligned vector loads/stores, no
        // duplicated state and no per-lane gather/scatter.
        int k=0;
        for(int span=0;span<2&&k<2*R;++span){
            const int dest=(p+k)&(N-1),limit=std::min(2*R,k+N-dest);
            int off=dest;
            for(;k+8<=limit;k+=8,off+=8){
                const auto a=_mm256_loadu_ps(t.row[j]+k),b=_mm256_loadu_ps(t.row[j+1]+k);
                const auto y=_mm256_mul_ps(sgn,_mm256_add_ps(a,_mm256_mul_ps(mix,_mm256_sub_ps(b,a))));
                _mm256_storeu_ps(correction.data()+off,_mm256_add_ps(_mm256_loadu_ps(correction.data()+off),y));
            }
            for(;k<limit;++k,++off){
                const float a=t.row[j][k],b=t.row[j+1][k];
                correction[off]+=float(sign)*(a+v*(b-a));
            }
        }
    }
    float finish(int64_t n,float input){
        raw[wrap(n)]=input;
        const int p=wrap(n-delay);
        const float y=raw[p]+correction[p];
        raw[p]=correction[p]=0;
        return y;
    }
};
struct Events {size_t count=0,intervals=0,maxEvents=0;bool overflow=false;};
struct Cubic {
    double A,B,C,Q;
    double eval(double x)const{return ((A*x+B)*x+C)*x+Q;}
    double derivative(double x)const{return (3*A*x+2*B)*x+C;}
};
template<typename Emit>
void crossings(double q0,double q1,double d0,double d1,int sub,int factor,int64_t n,Events& stats,Emit&&emit){
    const double delta=q1-q0;
    // Cubic Hermite. Forward/backward motion both supported, including net
    // zero crossings. Derivative control points prove monotonicity when all
    // have the same sign (no quadratic roots needed in that common case).
    const Cubic h{-2*delta+d0+d1,3*delta-2*d0-d1,d0,q0};
    const double mid=3*delta-d0-d1;
    const bool mono=(d0>=0&&mid>=0&&d1>=0)||(d0<=0&&mid<=0&&d1<=0);
    if(mono&&std::floor(q0)==std::floor(q1))return;
    double cuts[4]{0.,1.};int m=1;
    if(!mono){
        auto add=[&](double t){if(t>0&&t<1)cuts[m++]=t;};
        if(std::abs(h.A)>1e-20){
            const double disc=4*h.B*h.B-12*h.A*h.C;
            if(disc>0){const double x=std::sqrt(disc);add((-2*h.B+x)/(6*h.A));add((-2*h.B-x)/(6*h.A));}
        }else if(std::abs(h.B)>1e-20)add(-h.C/(2*h.B));
    }
    cuts[m++]=1.;std::sort(cuts,cuts+m);
    size_t found=0;
    for(int j=0;j+1<m;++j){
        const double l=cuts[j],r=cuts[j+1],lo=j==0?q0:h.eval(l),hi=j==m-2?q1:h.eval(r);
        if(lo==hi)continue;
        const int sign=hi>lo?1:-1;
        // Equality/tangency are not in the coherent test grid; fail closed
        // instead of claiming exact general event behavior.
        if((std::floor(lo)==lo||std::floor(hi)==hi)){stats.overflow=true;return;}
        const int from=int(std::ceil(std::min(lo,hi))),to=int(std::floor(std::max(lo,hi)));
        if(to-from>=8){stats.overflow=true;return;}
        for(int k=from;k<=to;++k){
            double left=l,right=r,x=l+(r-l)*(k-lo)/(hi-lo);
            bool certified=false;
#ifdef PMRING_BISECTION
            (void)certified;
#else
            // Fast safeguarded Newton followed by a monotonic bracket
            // certificate (not an unqualified small-residual criterion).
            // Each certified root is within 2^-26 in subinterval units.
            constexpr double tol=1./67108864.;
            for(int it=0;it<6;++it){
                const double y=h.eval(x)-k,der=h.derivative(x);
                if(std::abs(y)<=std::abs(der)*tol){
                    const double L=std::max(left,x-tol),U=std::min(right,x+tol);
                    if((h.eval(L)-k)*sign<=0 && (h.eval(U)-k)*sign>=0){certified=true;break;}
                }
                if(y*sign<0)left=x;else right=x;
                const double next=x-y/der;
                x=next>left&&next<right?next:(left+right)*.5;
            }
#endif
            if(!certified){
                for(int it=0;it<25;++it){
                    const double mid=(left+right)*.5;
                    if((h.eval(mid)<k)==(sign>0))left=mid;else right=mid;
                }
                x=(left+right)*.5;
            }
            const double t=(sub+x)/factor;
            emit(n-1,t,sign);++found;
        }
    }
    stats.count+=found;stats.intervals+=found>0;stats.maxEvents=std::max(stats.maxEvents,found);
}
}
