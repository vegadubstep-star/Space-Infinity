#include "GinActualTailCohort0928.h"
#if defined(__x86_64__)||defined(_M_X64)
#include "GinActualMathAvx20928.h"
#include <immintrin.h>
namespace infinity::gin0928::tail {
namespace {
#if defined(_MSC_VER)
#define GIN_INLINE __forceinline
#else
#define GIN_INLINE inline __attribute__((target("avx2"),always_inline))
#endif
using V=__m256;
GIN_INLINE V spl(float x){return _mm256_set1_ps(x);}
GIN_INLINE V add(V a,V b){return _mm256_add_ps(a,b);}
GIN_INLINE V sub(V a,V b){return _mm256_sub_ps(a,b);}
GIN_INLINE V mul(V a,V b){return _mm256_mul_ps(a,b);}
GIN_INLINE V div(V a,V b){return _mm256_div_ps(a,b);}
GIN_INLINE V half(V a){return mul(spl(.5f),a);}
GIN_INLINE V clamp(V x,float lo,float hi){return _mm256_max_ps(spl(lo),_mm256_min_ps(spl(hi),x));}
GIN_INLINE V tanh(V x,const math::TanhTable* table){
    if(table)return math::tanh8(x,*table);
    alignas(32) float v[8];_mm256_store_ps(v,x);
    for(auto& a:v)a=std::tanh(a);
    return _mm256_load_ps(v);
}
GIN_INLINE V tanhMask(V x,V active,const math::TanhTable* table){
    if(table)return math::tanh8(x,*table);
    alignas(32) float v[8];_mm256_store_ps(v,x);
    const int bits=_mm256_movemask_ps(active);
    for(int j=0;j<8;++j)if(bits&(1<<j))v[j]=std::tanh(v[j]);
    return _mm256_load_ps(v);
}
GIN_INLINE void melt(V& mid,V& side,V mask,float amount,const math::TanhTable* table){
    const auto d=spl(1+2*amount),c=spl(1+.15f*amount);
    const auto l=mul(div(tanhMask(mul(add(mid,side),d),mask,table),d),c);
    const auto r=mul(div(tanhMask(mul(sub(mid,side),d),mask,table),d),c);
    const auto m=add(mid,mul(spl(amount),sub(half(add(l,r)),mid)));
    const auto w=add(side,mul(spl(amount),sub(mul(half(sub(l,r)),spl(1-.12f*amount)),side)));
    mid=_mm256_blendv_ps(mid,m,mask);side=_mm256_blendv_ps(side,w,mask);
}
GIN_INLINE V colour(Bank::Colour& b,int ch,size_t base,V x,const AnalogueColourSettings& s,const math::TanhTable* table){
    if(!s.active)return x;
    auto z=_mm256_load_ps(b.memory[ch]+base);
    z=add(z,mul(spl(s.memorySlew),sub(add(x,mul(spl(s.memory),z)),z)));
    _mm256_store_ps(b.memory[ch]+base,z);
    auto shaped=mul(add(x,mul(spl(s.memory),z)),spl(1-s.memory));
    if(s.distort){
        const auto sat=mul(sub(tanh(mul(add(shaped,spl(s.bias)),spl(s.gain)),table),spl(s.centre)),spl(s.normalisation));
        shaped=s.shapeWet>=1?sat:add(shaped,mul(spl(s.shapeWet),sub(sat,shaped)));
    }
    const auto ac=add(sub(shaped,_mm256_load_ps(b.input[ch]+base)),mul(spl(s.dcCoefficient),_mm256_load_ps(b.output[ch]+base)));
    _mm256_store_ps(b.input[ch]+base,shaped);_mm256_store_ps(b.output[ch]+base,ac);
    return add(shaped,mul(spl(s.wet),sub(ac,shaped)));
}
GIN_INLINE V dc(Bank& b,int ch,size_t base,V x,double k){
    // The actual Voice has double dcInput/dcOutput and dcCoefficient.
    // Evaluate the original double expression, round to float before
    // assigning output state, then preserve its double representation.
    const auto gain=_mm256_set1_pd(k);
    const auto xl=_mm256_cvtps_pd(_mm256_castps256_ps128(x));
    const auto xr=_mm256_cvtps_pd(_mm256_extractf128_ps(x,1));
    const auto l=_mm256_cvtpd_ps(_mm256_add_pd(_mm256_sub_pd(xl,_mm256_load_pd(b.dcIn[ch]+base)),_mm256_mul_pd(gain,_mm256_load_pd(b.dcOut[ch]+base))));
    const auto r=_mm256_cvtpd_ps(_mm256_add_pd(_mm256_sub_pd(xr,_mm256_load_pd(b.dcIn[ch]+base+4)),_mm256_mul_pd(gain,_mm256_load_pd(b.dcOut[ch]+base+4))));
    _mm256_store_pd(b.dcIn[ch]+base,xl);_mm256_store_pd(b.dcIn[ch]+base+4,xr);
    _mm256_store_pd(b.dcOut[ch]+base,_mm256_cvtps_pd(l));_mm256_store_pd(b.dcOut[ch]+base+4,_mm256_cvtps_pd(r));
    return _mm256_insertf128_ps(_mm256_castps128_ps256(l),r,1);
}
GIN_INLINE V resonance(Bank& b,int ch,size_t base,V x,V wet,float k,int mode){
    if(mode!=0&&mode!=1&&mode!=4&&mode!=5){_mm256_store_ps(b.bass[ch]+base,spl(0));return x;}
    auto z=_mm256_load_ps(b.bass[ch]+base);
    z=add(z,mul(spl(k),sub(x,z)));_mm256_store_ps(b.bass[ch]+base,z);
    return add(x,mul(wet,z));
}
#undef GIN_INLINE
}
void meltEight(padframe0928::Packet* p,size_t base,float amount,const math::TanhTable* table) noexcept {
    if(amount<=0.f)return;
    alignas(32) float mid[8],side[8],direct[8],directSide[8],ga[8],gb[8];
    for(int j=0;j<8;++j){const auto& q=p[base+j];mid[j]=q.raw;side[j]=q.rawSide;direct[j]=q.bypass;directSide[j]=q.bypassSide;ga[j]=q.voiceGain1;gb[j]=q.voiceGain2;}
    const auto mask=_mm256_and_ps(_mm256_cmp_ps(_mm256_load_ps(ga),spl(.000001f),_CMP_GT_OQ),_mm256_cmp_ps(_mm256_load_ps(gb),spl(.000001f),_CMP_GT_OQ));
    if(!_mm256_movemask_ps(mask))return;
    auto m=_mm256_load_ps(mid),s=_mm256_load_ps(side),b=_mm256_load_ps(direct),bs=_mm256_load_ps(directSide);
    melt(m,s,mask,amount,table);melt(b,bs,mask,amount,table);
    _mm256_store_ps(mid,m);_mm256_store_ps(side,s);_mm256_store_ps(direct,b);_mm256_store_ps(directSide,bs);
    for(int j=0;j<8;++j){auto& q=p[base+j];q.raw=mid[j];q.rawSide=side[j];q.bypass=direct[j];q.bypassSide=directSide[j];}
}
void runEight(Bank& b,const padframe0928::Packet* p,size_t base,const float* level,SecondaryFilter* const* secondary,
              const Controls& c,const math::TanhTable* table,Result& out) noexcept {
    alignas(32) float mid[8],side[8],res[8],cut[8],sig[8],moving[8],rawSub[8],bypass[8],bypassSide[8],foundation[8];
    for(int j=0;j<8;++j){
        const auto& q=p[base+j];mid[j]=q.filtered;side[j]=q.filteredSide;res[j]=q.voiceRes;cut[j]=q.voiceFc;sig[j]=q.voiceSignature;moving[j]=q.movingDrive;
        rawSub[j]=q.rawSub;bypass[j]=q.bypass;bypassSide[j]=q.bypassSide;foundation[j]=q.foundation;
    }
    const auto wet=mul(mul(mul(_mm256_load_ps(sig),spl(c.filterMode==5?.075f:.125f)),clamp(div(_mm256_load_ps(res),spl(.95f)),0,1)),clamp(div(sub(_mm256_load_ps(cut),spl(60.f)),spl(180.f)),0,1));
    auto m=resonance(b,0,base,_mm256_load_ps(mid),wet,c.signature.bass,c.filterMode);
    auto w=resonance(b,1,base,_mm256_load_ps(side),wet,c.signature.bass,c.filterMode);
    // Exact existing secondary filter handles every mode/slew/crossfade.
    // A genuinely inactive Off state only clears its fresh flag.
    bool any=c.secondary.mode!=0;
    for(int j=0;j<8;++j)any|=secondary[j]->active;
    if(any){
        _mm256_store_ps(mid,m);_mm256_store_ps(side,w);
        for(int j=0;j<8;++j)secondary[j]->process(mid[j],side[j],c.secondary);
        m=_mm256_load_ps(mid);w=_mm256_load_ps(side);
    }else for(int j=0;j<8;++j)secondary[j]->fresh=false;
    if(c.character>0.f){
        const auto l=dc(b,0,base,add(m,w),c.dcCoefficient),r=dc(b,1,base,sub(m,w),c.dcCoefficient);
        m=half(add(l,r));w=half(sub(l,r));
    }
    const auto mv=_mm256_load_ps(moving);
    const auto modMask=_mm256_cmp_ps(mv,spl(0),_CMP_NEQ_OQ);
    if(_mm256_movemask_ps(modMask)){
        const auto ratio=div(add(spl(1),mul(spl(9),clamp(add(spl(c.drive),mul(spl(.45f),mv)),0,1))),spl(1+9*c.drive));
        m=_mm256_blendv_ps(m,tanhMask(mul(m,ratio),modMask,table),modMask);
        w=_mm256_blendv_ps(w,tanhMask(mul(w,ratio),modMask,table),modMask);
    }
    const auto bs=_mm256_load_ps(bypassSide),f=_mm256_load_ps(foundation);
    auto body=add(add(m,_mm256_load_ps(rawSub)),_mm256_load_ps(bypass));
    body=_mm256_blendv_ps(body,add(body,f),_mm256_cmp_ps(f,spl(0),_CMP_NEQ_OQ));
    auto vl=add(add(body,w),bs),vr=sub(sub(body,w),bs);
    const auto gain=_mm256_loadu_ps(level);
    if(c.filterMatch){
        alignas(32) float vL[8],vR[8];_mm256_store_ps(vL,vl);_mm256_store_ps(vR,vr);
        for(int j=0;j<8;++j){
            const auto& q=p[base+j];float inputMid=q.raw+q.rawSub+q.bypass;
            if(q.foundation!=0)inputMid+=q.foundation;
            const double powerWeight=double(level[j])*level[j];
            out.inputPower[j]=powerWeight*(inputMid*inputMid+(q.rawSide+q.bypassSide)*(q.rawSide+q.bypassSide));
            out.outputPower[j]=powerWeight*(double(vL[j])*vL[j]+double(vR[j])*vR[j])*.5;
        }
    }
    auto l=mul(vl,gain),r=mul(vr,gain);
    if(c.voltageBlend<.999999f){l=colour(b.colour,0,base,l,c.colour,table);r=colour(b.colour,1,base,r,c.colour,table);}
    if(c.voltageBlend>.000001f){
        const auto cl=mul(colour(b.voltage,0,base,vl,c.voltage,table),gain),cr=mul(colour(b.voltage,1,base,vr,c.voltage,table),gain);
        l=add(l,mul(spl(c.voltageBlend),sub(cl,l)));r=add(r,mul(spl(c.voltageBlend),sub(cr,r)));
    }
    _mm256_storeu_ps(out.left,l);_mm256_storeu_ps(out.right,r);
}
}
#endif
