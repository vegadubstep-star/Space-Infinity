#pragma once
// Local-only 8-note resident original control research. Requires AVX2, strict
// FP; not an actual processor integration or release. Canonical state imported
// and exported at tile boundaries. Original scalar cold paths.
#include "AnalogueCircuit.h"
#include "AnalogueResponse.h"
#include "MusicalTail.h"
#include "PreparedNoteKinetics.h"
#include "ExactExp2Cache.h"
#include "DriftFast.h"
#include "VoiceExtensions.h"
#include "GinPackedCutoff0928.h"
#include "GinActualMath0928.h"
#include <immintrin.h>
#include <cassert>
#include <cstdint>
#include <cstring>
namespace infinity::gin0928::resident {
using D=__m256d;using F=__m256;
inline D d(double x){return _mm256_set1_pd(x);}
inline F f(float x){return _mm256_set1_ps(x);}
inline D ad(D a,D b){return _mm256_add_pd(a,b);}
inline D su(D a,D b){return _mm256_sub_pd(a,b);}
inline D mu(D a,D b){return _mm256_mul_pd(a,b);}
inline F ad(F a,F b){return _mm256_add_ps(a,b);}
inline F su(F a,F b){return _mm256_sub_ps(a,b);}
inline F mu(F a,F b){return _mm256_mul_ps(a,b);}
inline D sin4(D x) {
    constexpr double p=3.1415926535897932384626433832795;
    auto wrap=[&](D a){a=_mm256_blendv_pd(a,su(a,d(2*p)),_mm256_cmp_pd(a,d(p),_CMP_GT_OQ));return _mm256_blendv_pd(a,ad(a,d(2*p)),_mm256_cmp_pd(a,d(-p),_CMP_LT_OQ));};
    auto y=wrap(wrap(x));
    y=_mm256_blendv_pd(y,su(d(p),y),_mm256_cmp_pd(y,d(p*.5),_CMP_GT_OQ));
    y=_mm256_blendv_pd(y,su(d(-p),y),_mm256_cmp_pd(y,d(-p*.5),_CMP_LT_OQ));
    auto z=mu(y,y);
    auto c=d(-1./1307674368000.);
    c=ad(mu(c,z),d(1./6227020800.));c=ad(mu(c,z),d(-1./39916800.));c=ad(mu(c,z),d(1./362880.));
    c=ad(mu(c,z),d(-1./5040.));c=ad(mu(c,z),d(1./120.));c=ad(mu(c,z),d(-1./6.));
    return ad(y,mu(mu(y,z),c));
}
inline __m128 exp4(__m128 x) {
    auto v=_mm256_cvtps_pd(x);
    auto adj=_mm256_blendv_pd(d(.5),d(-.5),_mm256_cmp_pd(v,d(0),_CMP_LT_OQ));
    auto nInt=_mm256_cvttpd_epi32(ad(v,adj));
    auto n=_mm256_cvtepi32_pd(nInt);
    auto r=mu(su(v,n),d(.693147180559945309417232121458));
    auto p=d(1./362880.);
    p=ad(mu(p,r),d(1./40320.));p=ad(mu(p,r),d(1./5040.));p=ad(mu(p,r),d(1./720.));
    p=ad(mu(p,r),d(1./120.));p=ad(mu(p,r),d(1./24.));p=ad(mu(p,r),d(1./6.));
    p=ad(mu(p,r),d(.5));p=ad(mu(p,r),d(1));p=ad(mu(p,r),d(1));
    auto bits=_mm256_slli_epi64(_mm256_cvtepi32_epi64(_mm_add_epi32(nInt,_mm_set1_epi32(1023))),52);
    auto e=_mm256_cvtpd_ps(mu(p,_mm256_castsi256_pd(bits)));
    int mask=_mm256_movemask_pd(_mm256_cmp_pd(_mm256_andnot_pd(d(-0.),v),d(8),_CMP_NLE_UQ));
    if(mask){float in[4],out[4];_mm_storeu_ps(in,x);_mm_storeu_ps(out,e);for(int i=0;i<4;i++)if(mask&(1<<i))out[i]=std::exp2(in[i]);e=_mm_loadu_ps(out);}
    return e;
}
// Two four-double resident lanes. The complete original envelope state is
// stored here; cold fallbacks roundtrip only the affected four-note pack.
using S=__m128;
inline S s(float x){return _mm_set1_ps(x);}
inline S ad(S a,S b){return _mm_add_ps(a,b);}
inline S su(S a,S b){return _mm_sub_ps(a,b);}
inline S mu(S a,S b){return _mm_mul_ps(a,b);}
inline D ld(const double*x){return _mm256_loadu_pd(x);}
inline S lf(const float*x){return _mm_loadu_ps(x);}
inline void st(double*x,D a){_mm256_storeu_pd(x,a);}
inline void st(float*x,S a){_mm_storeu_ps(x,a);}
inline bool all(D a){return _mm256_movemask_pd(a)==15;}
inline bool any(D a){return _mm256_movemask_pd(a)!=0;}
inline D eq(D a,D b){return _mm256_cmp_pd(a,b,_CMP_EQ_OQ);}
inline D lt(D a,D b){return _mm256_cmp_pd(a,b,_CMP_LT_OQ);}
inline D le(D a,D b){return _mm256_cmp_pd(a,b,_CMP_LE_OQ);}
inline D absd(D a){return _mm256_andnot_pd(d(-0.),a);}
inline D choose(D a,D b,D m){return _mm256_blendv_pd(a,b,m);}
inline S choose(S a,S b,S m){return _mm_blendv_ps(a,b,m);}
inline D cv(S a){return _mm256_cvtps_pd(a);}
inline S cf(D a){return _mm256_cvtpd_ps(a);}
inline D div(D a,D b){return _mm256_div_pd(a,b);}
inline bool eq4(const float* a,float b){return _mm_movemask_ps(_mm_cmpeq_ps(lf(a),s(b)))==15;}
inline bool eq4(const int* a,int b){return _mm_movemask_epi8(_mm_cmpeq_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(a)),_mm_set1_epi32(b)))==65535;}

#define ENV_DOUBLE(X) X(phase) X(sustainRate) X(cachedK) X(cachedDenominator) X(recurrencePhase) X(recurrenceStep) X(recurrenceFactor) X(recurrenceValue)
#define ENV_FLOAT(X) X(level) X(releaseLevel) X(decayLevel) X(sustainSlew) X(cachedCurve)
#define ENV_INT(X) X(stage) X(recurrenceSamples)
struct Envelope8 {
#define DECLD(x) alignas(32) double x[8];
#define DECLF(x) alignas(32) float x[8];
#define DECLI(x) alignas(32) int x[8];
    ENV_DOUBLE(DECLD) ENV_FLOAT(DECLF) ENV_INT(DECLI)
#undef DECLD
#undef DECLF
#undef DECLI
    alignas(32) double times[4][8];
    bool hold[8]{};
    void put(int k,const AnalogueEnvelope& a)noexcept{
#define PUT(x) x[k]=a.x;
        ENV_DOUBLE(PUT) ENV_FLOAT(PUT) ENV_INT(PUT)
#undef PUT
    }
    AnalogueEnvelope get(int k)const noexcept{
        AnalogueEnvelope a;
#define GET(x) a.x=x[k];
        ENV_DOUBLE(GET) ENV_FLOAT(GET) ENV_INT(GET)
#undef GET
        return a;
    }
    void setTimes(int k,const AnalogueEnvelope::PreparedTimes& t)noexcept{
        times[0][k]=t.attackStep;times[1][k]=t.decayStep;times[2][k]=t.releaseStep;times[3][k]=t.holdStep;hold[k]=t.hasHold;
    }
    AnalogueEnvelope::PreparedTimes getTimes(int k)const noexcept{
        return {times[0][k],times[1][k],times[2][k],times[3][k],hold[k]};
    }
    uint64_t packed=0,cold=0;
    // Fast homogeneous pack with no event before this sample. No speculation
    // over stage transitions; every reanchor is the original function.
    bool fast(int k,unsigned released,double sr,float sustain,const float* curve,const float* sustainLanes=nullptr)noexcept{
        const int q=stage[k];
        if(!eq4(stage+k,q))return false;
        if(q!=3&&(released&(15u<<k)))return false;
        if(q==2){
            if(!all(eq(ld(sustainRate+k),d(sr))))return false;
            const S x=lf(level+k),sus=sustainLanes?lf(sustainLanes+k):s(sustain);
            st(level+k,ad(x,mu(lf(sustainSlew+k),su(sus,x))));
            return true;
        }
        if(q<0||q>4)return false;
        const int index=q==0?0:q==1?1:q==3?2:3;
        const D step=ld(times[index]+k);
        const D t=ad(ld(phase+k),step);
        if(!all(_mm256_and_pd(le(d(0),t),lt(t,d(1)))))return false;
        if(q==4){st(phase+k,t);st(level+k,s(1));return true;}
        if(!eq4(cachedCurve+k,curve[index])||!all(eq(ld(recurrenceStep+k),step)))return false;
        if(!all(le(d(.00001),absd(ld(cachedK+k)))))return false;
        const auto old=_mm_loadu_si128(reinterpret_cast<const __m128i*>(recurrenceSamples+k));
        if(_mm_movemask_epi8(_mm_cmpgt_epi32(old,_mm_set1_epi32(62))))return false;
        if(!all(le(absd(su(su(t,ld(recurrencePhase+k)),step)),d(1.e-12))))return false;
        const auto value=mu(ld(recurrenceValue+k),ld(recurrenceFactor+k));
        const auto charge=cf(div(su(d(1),value),ld(cachedDenominator+k)));
        const S sus=sustainLanes?lf(sustainLanes+k):s(sustain);
        const S result=q==0?charge:q==3?mu(lf(releaseLevel+k),su(s(1),charge)):
          ad(sus,mu(su(lf(decayLevel+k),sus),su(s(1),charge)));
        st(level+k,result);st(phase+k,t);st(recurrencePhase+k,t);st(recurrenceValue+k,value);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(recurrenceSamples+k),_mm_add_epi32(old,_mm_set1_epi32(1)));
        return true;
    }
    // active is a mask: released musical-tail lanes may not touch amp state.
    void step(unsigned active,unsigned released,double sr,float sustain,const float* curve,const float* sustainLanes=nullptr)noexcept{
        for(int k=0;k<8;k+=4){
            if(!(active&(15u<<k)))continue;
            if((active&(15u<<k))==(15u<<k)&&fast(k,released,sr,sustain,curve,sustainLanes)){packed+=4;continue;}
            for(int i=k;i<k+4;++i)if(active&(1u<<i)){
                auto a=get(i);a.nextPrepared(bool(released&(1u<<i)),sr,sustainLanes?sustainLanes[i]:sustain,curve[0],curve[1],curve[2],getTimes(i));put(i,a);++cold;
            }
        }
    }
};
#undef ENV_DOUBLE
#undef ENV_FLOAT
#undef ENV_INT

struct Tail8 {
    alignas(32) double remaining[8],stepSize[8];
    alignas(32) float start[8],curve[8];
    alignas(32) int update[8],active[8];
    uint64_t packed=0,cold=0;
    void put(int i,const MusicalTail&t){remaining[i]=t.remaining;stepSize[i]=t.step;start[i]=t.start;curve[i]=t.curve;update[i]=t.update;active[i]=t.active;}
    MusicalTail get(int i)const{MusicalTail t;t.remaining=remaining[i];t.step=stepSize[i];t.start=start[i];t.curve=curve[i];t.update=update[i];t.active=active[i]!=0;return t;}
    void step(unsigned released,double sr,const float* seconds,float contour,float* out) {
        for(int k=0;k<8;k+=4){
            if(!(released&(15u<<k)))continue;
            const auto u=_mm_loadu_si128(reinterpret_cast<const __m128i*>(update+k));
            if((released&(15u<<k))==(15u<<k)&&eq4(active+k,1)&&_mm_movemask_epi8(_mm_cmpgt_epi32(u,_mm_setzero_si128()))==65535){
                const auto rem=_mm256_max_pd(d(0),su(ld(remaining+k),ld(stepSize+k)));
                st(remaining+k,rem);const auto t=cf(rem),c=lf(curve+k);
                st(out+k,mu(lf(start+k),mu(mu(t,t),ad(mu(c,t),su(s(1),c)))));
                _mm_storeu_si128(reinterpret_cast<__m128i*>(update+k),_mm_sub_epi32(u,_mm_set1_epi32(1)));packed+=4;
            }else for(int i=k;i<k+4;i++)if(released&(1u<<i)){
                auto t=get(i);out[i]=t.next(out[i],seconds[i],sr,contour);put(i,t);++cold;
            }
        }
    }
};

#define COEFF_D(X) X(previousRate) X(g) X(acidG) X(anchorFrequency) X(anchorG) X(anchorAcidG) X(anchorOnePole) X(anglePerHz)
#define COEFF_F(X) X(previousFrequency) X(onePole)
#define COEFF_I(X) X(previousMode)
struct Coeff8{
#define DECLD(x) alignas(32) double x[8];
#define DECLF(x) alignas(32) float x[8];
#define DECLI(x) alignas(32) int x[8];
    COEFF_D(DECLD) COEFF_F(DECLF) COEFF_I(DECLI)
#undef DECLD
#undef DECLF
#undef DECLI
    bool previousStereo[8],previousContinuous[8];
    uint64_t packed=0,cold=0;
    void put(int k,const VoiceFilterCoefficients&a){
#define PUT(x) x[k]=a.x;
        COEFF_D(PUT) COEFF_F(PUT) COEFF_I(PUT)
#undef PUT
        previousStereo[k]=a.previousStereo;previousContinuous[k]=a.previousContinuous;
    }
    VoiceFilterCoefficients get(int k)const{
        VoiceFilterCoefficients a;
#define GET(x) a.x=x[k];
        COEFF_D(GET) COEFF_F(GET) COEFF_I(GET)
#undef GET
        a.previousStereo=previousStereo[k];a.previousContinuous=previousContinuous[k];return a;
    }
    static D tanSmall(D x){const auto z=mu(x,x);return mu(x,ad(d(1),mu(z,ad(d(1./3.),mu(z,d(2./15.))))));}
    static D expm1Small(D x){return mu(x,ad(d(1),mu(x,ad(d(.5),mu(x,ad(d(1./6.),div(x,d(24))))))));}
    static D tanAdd(D a,D z){const auto t=tanSmall(z);return div(ad(a,t),su(d(1),mu(a,t)));}
    void step(const float* freq,double sr,int mode,bool stereo,bool cont){
        for(int k=0;k<8;k+=4){
            bool ok=cont&&eq4(previousMode+k,mode)&&all(eq(ld(previousRate+k),d(sr)));
            for(int i=k;ok&&i<k+4;i++)ok=previousStereo[i]==stereo&&previousContinuous[i];
            const D df=mu(su(cv(lf(freq+k)),ld(anchorFrequency+k)),ld(anglePerHz+k));
            if(ok&&all(le(absd(df),d(.002)))){
                const S f=lf(freq+k),old=lf(previousFrequency+k),same=_mm_cmpeq_ps(f,old);
                auto mask= _mm256_castsi256_pd(_mm256_cvtepi32_epi64(_mm_castps_si128(same)));
                const auto keep=[&](double* dest,D v){st(dest+k,choose(v,ld(dest+k),mask));};
                const bool svf=mode>=1&&mode<=5,pole=mode<5&&(!stereo||mode==0),acid=mode==6;
                keep(g,svf?tanAdd(ld(anchorG+k),df):d(0));
                auto anchor=ld(anchorOnePole+k);
                auto p=pole?cf(su(anchor,mu(su(d(1),anchor),expm1Small(mu(d(-2),df))))):s(0);
                st(onePole+k,choose(p,lf(onePole+k),same));
                keep(acidG,acid?tanAdd(ld(anchorAcidG+k),div(df,d(1.15))):d(0));
                st(previousFrequency+k,f);packed+=4;
            }else for(int i=k;i<k+4;i++){auto a=get(i);a.update(freq[i],sr,mode,stereo,cont);put(i,a);++cold;}
        }
    }
};
#undef COEFF_D
#undef COEFF_F
#undef COEFF_I

// Bounded original cutoff math on resident arrays (no Lane/Result staging).
// Exact libm cache remains untouched here and may resume on unsupported lanes.
// Eligible finite phases are from actual lifePhase recurrence.
struct Core8 {
    Envelope8 filter,amp;
    Tail8 tail;
    Coeff8 coeff;
    alignas(32) float env[8],smooth[8],cal[8],velocity[8],tuneA[8],tuneB[8],tailSeconds[2][8],seconds[8],key[8],df[8],sub[8];
    alignas(32) double life[8],noteSeconds[8],pitch[8],note[8],glide[8],glideStart[8],cachedExponent[8],cachedPitch[8],frequency[8],rateA[8],rateB[8],ratioA[8],ratioB[8];
    std::array<AnalogueDrift,8> drift;
    std::array<ExactExp2Cache,8> exactCutoff;
    alignas(32) float driftA[8],driftB[8];
    uint64_t cutoffPacked=0,cutoffCold=0,driftCold=0;
    void cutoff(const cutoff::Inputs& c,double sr,float motion,const float* motionLanes=nullptr){
        for(int k=0;k<8;k+=4){
            auto x=ad(ld(life+k),d(1.7/sr));
            x=choose(x,su(x,d(6.283185307179586476925286766559)),_mm256_cmp_pd(x,d(6.283185307179586476925286766559),_CMP_GT_OQ));
            st(life+k,x);
            auto p=cv(lf(cal+k));auto angle=ad(x,cv(mu(lf(cal+k),s(3))));
            if(c.keyTrack>0)st(key+k,mu(cf(div(su(ld(pitch+k),d(60)),d(12))),s(std::clamp(c.keyTrack,0.f,1.f))));else st(key+k,s(0));
            if(c.soundLife!=0&&any(_mm256_cmp_pd(absd(angle),d(12.56637061435917295385),_CMP_NLE_UQ))){
                for(int j=k;j<k+4;j++){
                    cutoff::Lane a{life[j],cal[j],motionLanes?motionLanes[j]:motion,filter.level[j],velocity[j],key[j],smooth[j]};
                    smooth[j]=cutoff::scalar(c,a).smooth;++cutoffCold;
                }
                continue;
            }
            const S ca=lf(cal+k),mo=motionLanes?lf(motionLanes+k):s(motion);
            auto e=ad(c.soundLife!=0?mu(s(c.soundLife*.07f),cf(ad(sin4(angle),p))):s(0),mu(mo,s(2)));
            e=ad(e,mu(s(c.filterAmount),lf(filter.level+k)));
            e=ad(e,mu(su(lf(velocity+k),s(c.velocityCentre)),s(c.filterVelocity)));
            e=ad(e,c.upgraded?mu(mu(ca,s(c.character)),s(.09f)):s(0));
            e=ad(e,mu(mu(ca,s(c.spread)),s(c.spreadScale)));
            if(c.keyTrack>0)e=ad(e,lf(key+k));
            auto t=_mm_max_ps(s(20),_mm_min_ps(s(c.upper),mu(s(c.fc),exp4(e))));
            auto o=lf(smooth+k);
            st(smooth+k,choose(ad(o,mu(s(c.smoothing),su(t,o))),t,_mm_cmple_ps(o,s(0))));cutoffPacked+=4;
        }
    }
    // Exact original rate math; only its pure independent note expressions
    // vectorized, RNG advancement remains AnalogueDrift::next once per age.
    static D fine(D x){
        auto y=mu(x,d(.69314718055994530942));
        auto v=ad(d(1./24),mu(y,d(1./120)));
        v=ad(d(1./6),mu(y,v));v=ad(d(.5),mu(y,v));v=ad(d(1),mu(y,v));v=ad(d(1),mu(y,v));
        int m=_mm256_movemask_pd(_mm256_cmp_pd(absd(x),d(.125),_CMP_NLE_UQ));
        if(m){double in[4],out[4];st(in,x);st(out,v);for(int i=0;i<4;i++)if(m&(1<<i))out[i]=finePitchRatio(in[i]);v=ld(out);}
        return v;
    }
    static D ratios(S dr,S cal,const DriftControls& c,const std::array<float,2>& board,bool b,float signature){
        const auto w=cv(dr),v=cv(cal);
        const auto signatureRatio=signature>0?ad(d(1),mu(mu(d(signature),ad(mu(d(.70),w),mu(d(.35),v))),d(.69314718055994530942/1200.))):d(1);
        if(c.signatureOnly())return signatureRatio;
        const auto a=div(mu(w,d(b?c.extensionB:c.extensionA)),d(1200));
        const auto lifeTerm=div(mu(d(c.soundLife),ad(mu(d(3.5),w),cv(mu(s(2),cal)))),d(1200));
        const auto charTerm=div(mu(d(c.character),ad(mu(w,d(2.5)),c.upgraded?cv(mu(cal,s(2))):d(0))),d(1200));
        const double boardTerm=b?(board[0]*.8+board[1]*.2)*c.thermal*c.thermalScale:double(board[0]*c.thermal*c.thermalScale);
        const auto driftTerm=div(ad(ad(mu(mu(w,d(c.wander)),d(c.wanderScale)),d(boardTerm)),cv(mu(mu(cal,s(c.voiceSpread)),s(c.pitchScale)))),d(1200));
        return mu(fine(ad(ad(ad(a,lifeTerm),charTerm),driftTerm)),signatureRatio);
    }
    void pitchAndDrift(double sr,double glideSeconds,double glideStep,float driftSlew,int driftInterval,
                       const DriftControls& c,const std::array<float,2>& board,float signature,double concertPitch,double bendRatio,
                       float motion25,float static25,const float* pitchOffset,double tune1,double tune2,const float* motion25Lanes=nullptr){
        for(int i=0;i<8;i++){auto v=drift[i].next(driftSlew,driftInterval);driftA[i]=v[0];driftB[i]=v[1];}
        for(int k=0;k<8;k+=4){
            auto old=ld(glide+k),t=_mm256_min_pd(d(1),ad(old,d(glideStep))),no=ld(note+k),start=ld(glideStart+k);
            const auto stop=glideSeconds<=0?eq(d(0),d(0)):_mm256_cmp_pd(old,d(1),_CMP_GE_OQ);
            st(glide+k,choose(t,d(1),stop));
            st(pitch+k,choose(ad(start,mu(su(no,start),mu(mu(t,t),su(d(3),mu(d(2),t))))),no,stop));
            st(noteSeconds+k,ad(ld(noteSeconds+k),d(1/sr)));
            const auto motion=motion25Lanes?lf(motion25Lanes+k):s(motion25);
            auto exponent=div(su(ad(ad(ld(pitch+k),cv(lf(pitchOffset+k))),cv(mu(s(4),ad(s(static25),motion)))),d(69)),d(12));
            double e[4];st(e,exponent);
            const auto mask=_mm256_movemask_pd(_mm256_cmp_pd(exponent,ld(cachedExponent+k),_CMP_NEQ_UQ));
            if(mask)for(int j=0;j<4;j++)if(mask&(1<<j)){cachedExponent[k+j]=e[j];cachedPitch[k+j]=std::pow(2.,e[j]);}
            const auto freq=mu(d(concertPitch*bendRatio),ld(cachedPitch+k));st(frequency+k,freq);
            const auto ra=ratios(lf(driftA+k),lf(tuneA+k),c,board,false,signature),rb=ratios(lf(driftB+k),lf(tuneB+k),c,board,true,signature);
            st(ratioA+k,ra);st(ratioB+k,rb);
            st(rateA+k,div(mu(mu(freq,d(tune1)),ra),d(sr)));
            st(rateB+k,div(mu(mu(freq,d(tune2)),rb),d(sr)));
        }
    }
};
}

