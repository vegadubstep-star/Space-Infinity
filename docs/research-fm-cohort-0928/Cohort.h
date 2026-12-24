#pragma once
#include "Ring.h"
#include "VectorGate.h"
namespace pmring {
struct Pair {float mid,side;};
struct Cohort {
    // Fixed weights throughout all samples in the support of each event.
    // NOTE: changing weights requires a different, explicitly validated path.
    std::array<float,N> mid{},side{},rawMid{},rawSide{};
    void deposit(const Polyphase&t,int64_t start,double f,int sign,float w,float s){
        assert(f>=0.&&f<1.);
        const int p=Ring::wrap(start-R+1);
        if(f==0.){
            for(int k=0;k<2*R;++k){const int i=(p+k)&(N-1);const float y=k==R-1?1.f:float(sign)*t.row[0][k];mid[i]+=w*y;side[i]+=s*y;}
            return;
        }
        const double x=f*fracN;const int j=std::min(fracN-1,int(x));
        const float v=float(x-j);
        const auto frac=_mm256_set1_ps(v),sgn=_mm256_set1_ps(float(sign)),wm=_mm256_set1_ps(w),ws=_mm256_set1_ps(s);
        int k=0;
        for(int span=0;span<2&&k<2*R;++span){
            const int dest=(p+k)&(N-1),limit=std::min(2*R,k+N-dest);int off=dest;
            for(;k+8<=limit;k+=8,off+=8){
                const auto a=_mm256_loadu_ps(t.row[j]+k),b=_mm256_loadu_ps(t.row[j+1]+k);
                const auto y=_mm256_mul_ps(sgn,_mm256_add_ps(a,_mm256_mul_ps(frac,_mm256_sub_ps(b,a))));
                _mm256_storeu_ps(mid.data()+off,_mm256_add_ps(_mm256_loadu_ps(mid.data()+off),_mm256_mul_ps(wm,y)));
                _mm256_storeu_ps(side.data()+off,_mm256_add_ps(_mm256_loadu_ps(side.data()+off),_mm256_mul_ps(ws,y)));
            }
            for(;k<limit;++k,++off){const float a=t.row[j][k],b=t.row[j+1][k],y=float(sign)*(a+v*(b-a));mid[off]+=w*y;side[off]+=s*y;}
        }
    }
    Pair finish(int64_t n,float m,float s){
        const int i=Ring::wrap(n),p=Ring::wrap(n-delay);rawMid[i]=m;rawSide[i]=s;
        const Pair out{rawMid[p]+mid[p],rawSide[p]+side[p]};
        rawMid[p]=rawSide[p]=mid[p]=side[p]=0;
        return out;
    }
};
inline Pair separate(std::array<Ring,16>&r,const Polyphase&t,Events&ev,int64_t n,double*phase,const double*step,int factor,const double*mod,const double*der,const float*w,const float*s){
    vectorGate(phase,step,factor,n,mod,der,ev,[&](int tap,int64_t start,double frac,int sign){r[tap].packed(t,start,frac,sign);});
    Pair mix{};
    for(int i=0;i<16;++i){
        const double q=phase[i]+step[i]+mod[factor];
        const float y=r[i].finish(n,float(2*(q-std::floor(q))-1));
        mix.mid+=y*w[i];mix.side+=y*s[i];
        phase[i]+=step[i];phase[i]-=std::floor(phase[i]);
    }return mix;
}
inline Pair cohort(Cohort&r,const Polyphase&t,Events&ev,int64_t n,double*phase,const double*step,int factor,const double*mod,const double*der,const float*w,const float*s){
    vectorGate(phase,step,factor,n,mod,der,ev,[&](int tap,int64_t start,double frac,int sign){r.deposit(t,start,frac,sign,w[tap],s[tap]);});
    // Compute exact raw phase operations across four lanes. Keep same
    // reduction order for raw weighted samples.
    Pair mix{};
    for(int i=0;i<16;i+=4){
        const auto q=_mm256_add_pd(_mm256_loadu_pd(phase+i),_mm256_loadu_pd(step+i));
        const auto p=_mm256_add_pd(q,_mm256_set1_pd(mod[factor]));
        const auto y=_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_mul_pd(_mm256_set1_pd(2.),_mm256_sub_pd(p,_mm256_floor_pd(p))),_mm256_set1_pd(1.)));
        alignas(16)float m[4],a[4];_mm_store_ps(m,_mm_mul_ps(y,_mm_loadu_ps(w+i)));_mm_store_ps(a,_mm_mul_ps(y,_mm_loadu_ps(s+i)));
        _mm256_storeu_pd(phase+i,_mm256_sub_pd(q,_mm256_floor_pd(q)));
        for(int j=0;j<4;++j){mix.mid+=m[j];mix.side+=a[j];}
    }return r.finish(n,mix.mid,mix.side);
}
}
