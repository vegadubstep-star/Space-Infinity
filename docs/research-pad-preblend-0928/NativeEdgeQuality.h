#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace infinity::nativeedge {
// Native-rate symmetric band-limited step correction. 32-sample Blackman-
// windowed sinc impulse, evaluated at 1/256-sample fractional positions.
// It removes the discontinuity rather than low-passing the full voice.
// The invariant is: raw saw minus 2*(filteredStep - unitStep), raw pulse
// plus the rising-edge correction minus the falling-edge correction.
class StepTable {
public:
    static constexpr int resolution=256, rawRadius=16, cleanRadius=24;
    explicit StepTable(bool clean=false,int radiusOverride=0,int triangleHalf=resolution/4) noexcept
        : radius(radiusOverride?radiusOverride:(clean?cleanRadius:rawRadius)),points(radius*resolution) {

        constexpr double pi=3.1415926535897932384626433832795, fc=.42;
        auto impulse=[&](double t){
            const double sinc=t==0?2*fc:std::sin(2*pi*fc*t)/(pi*t);
            // Raw retains the established 32-sample edge. Clean uses a
            // 48-sample four-term Blackman-Harris window, same cutoff,
            // giving a deeper stopband without a blanket EQ.
            const double a=pi*t/radius;
            const double window=clean?.35875+.48829*std::cos(a)+.14128*std::cos(2*a)+.01168*std::cos(3*a)
                                     :.42+.5*std::cos(a)+.08*std::cos(2*a);
            return sinc*window;
        };
        std::array<double,cleanRadius*resolution+1> area{};
        std::array<double,cleanRadius*resolution+1> h{};
        for(int i=0;i<=points;++i)h[size_t(i)]=impulse(double(i)/resolution);
        // The legacy clean VCO applies a PolyBLEP at 4x; its continuous
        // triangular smoothing has a quarter-host-sample half-width.
        // Convolution of the clean sinc with that normalized triangle
        // retains this actual harmonic-shaping principle at native rate.
        if(clean){
            auto source=h;
            const int half=triangleHalf;
            for(int i=0;i<=points;++i){
                double sum=0;
                for(int j=-half+1;j<half;++j){
                    const int k=std::abs(i+j);
                    if(k<=points)sum+=source[size_t(k)]*double(half-std::abs(j));
                }
                h[size_t(i)]=sum/double(half*half);
            }
        }
        for(int i=points-1;i>=0;--i)
            area[size_t(i)]=area[size_t(i+1)]+.5*(h[size_t(i)]+h[size_t(i+1)])/resolution;
        const double norm=2*area[0];
        for(int i=0;i<=points;++i)tail[size_t(i)]=float(-area[size_t(i)]/norm);
        tail[0]=-.5f;tail[points]=0;
    }
    float at(double samples) const noexcept{
        if(!(samples>=0&&samples<radius))return 0;
        const double x=samples*resolution;
        const int i=int(x);const float f=float(x-i);
        return tail[size_t(i)]+f*(tail[size_t(i+1)]-tail[size_t(i)]);
    }
    // Caller proves support via the phase-domain extent, which may round
    // at its endpoint. Clamp in table coordinates, preserving the guard.
    float within(double samples) const noexcept {
        const double x=(std::min)(samples*resolution,double(points));
        const int i=int(x);const float f=float(x-i);
        return tail[size_t(i)]+f*(tail[size_t(i+1)]-tail[size_t(i)]);
    }
    // Use phase-domain reciprocal already scaled to table coordinates.
    // The caller clamps or proves the distance is inside support.
    float coordinate(double x) const noexcept{
        const int i=int(x);const float f=float(x-i);
        return tail[size_t(i)]+f*(tail[size_t(i+1)]-tail[size_t(i)]);
    }
    const float* data() const noexcept{return tail.data();}
    const int radius,points;
private:
    std::array<float,cleanRadius*resolution+2> tail{};
};
inline const StepTable& table(bool clean=false) noexcept {
    static const StepTable raw(false),filtered(true);
    return clean?filtered:raw;
}
// Integral of the existing raw bandlimited step residual. A triangle
// has continuous values but slope jumps of +/-8 cycles^-1; summing both
// sides of every periodic slope jump removes folded high harmonics without
// modifying the fundamental, scan/warp path or legacy 4x renderer.
class RawTriangleRamp {
public:
    static constexpr int radius=StepTable::rawRadius, points=radius*StepTable::resolution;
    explicit RawTriangleRamp(const StepTable& step) noexcept {
        double acc=0;
        const auto* s=step.data();
        for(int i=points-1;i>=0;--i){
            acc-=.5*(double(s[i])+s[i+1])/StepTable::resolution;
            values[size_t(i)]=float(acc);
        }
    }
    float coordinate(double x) const noexcept {
        const int i=int(x);const float f=float(x-i);
        return values[size_t(i)]+f*(values[size_t(i+1)]-values[size_t(i)]);
    }
    float value(double distance,double extent,double scale) const noexcept {
        return distance<extent?coordinate((std::min)(distance*scale,double(points))):0.f;
    }
    float periodic(double p,double extent,double scale) const noexcept {
        const double opposite=1-p;
        if(extent<=.5)return value((std::min)(p,opposite),extent,scale);
        if(extent<=1.)return value(p,extent,scale)+value(opposite,extent,scale);
        float sum=0;
        for(double x=p;x<extent;x+=1.)sum+=value(x,extent,scale);
        for(double x=opposite;x<extent;x+=1.)sum+=value(x,extent,scale);
        return sum;
    }
    float sample(double phase,double increment) const noexcept {
        const double step=std::abs(increment);
        if(!(step<.5))return 0.f;
        const double halfDistance=std::abs(phase-.5);
        const float raw=float(4*halfDistance-1);
        if(step<1.e-300)return raw; // below float correction range; avoid reciprocal overflow
        const double extent=radius*step;
        if(extent<=.5){
            const double zeroDistance=(std::min)(phase,1-phase);
            if(halfDistance>=extent&&zeroDistance>=extent)return raw;
            const double scale=StepTable::resolution/step;
            return raw+float(8*step)*(value(halfDistance,extent,scale)-value(zeroDistance,extent,scale));
        }
        const double scale=StepTable::resolution/step,other=phase<.5?phase+.5:phase-.5;
        return raw+float(8*step)*(periodic(other,extent,scale)-periodic(phase,extent,scale));
    }
    const float* data() const noexcept{return values.data();}
private:
    std::array<float,points+2> values{};
};
inline const RawTriangleRamp& rawTriangleRamp() noexcept {
    static const RawTriangleRamp ramp(table(false));return ramp;
}
inline void prepare() noexcept{(void)table(false);(void)table(true);(void)rawTriangleRamp();}
inline double wrap(double phase) noexcept{
    return phase>=0&&phase<1?phase:phase-std::floor(phase);
}
// All nearby periodic discontinuities are included (even when the correction
// spans multiple periods). The number of iterations is bounded by radius/2
// at every valid sub-Nyquist increment. Exact zero incurs no correction.
inline float correction(double wrapped,double increment,const StepTable& t=table()) noexcept{
    const double step=std::abs(increment);
    if(!(step>0&&step<.5))return 0;
    const double extent=t.radius*step;
    if(wrapped>=extent&&1-wrapped>=extent)return 0;
    const double inv=1/step;
    float result=0;
    for(double d=wrapped;d<extent;d+=1)result+=t.at(d*inv);
    for(double d=1-wrapped;d<extent;d+=1)result-=t.at(d*inv);
    return 2*result;
}
// Prepared once per tap, not once per edge. In the common musical range the
// kernel spans no more than one oscillator period. Use bounded lookups without
// the generic periodic loop; higher pitches keep every overlapping edge.
struct EdgeLookup {
    const StepTable& t;
    double extent, inv;
    bool valid;
    EdgeLookup(const StepTable& table, double increment) noexcept
        : t(table), extent(table.radius*std::abs(increment)),
          inv(increment!=0?1/std::abs(increment):0),
          valid(std::abs(increment)>0&&std::abs(increment)<.5) {}
    float at(double wrapped) const noexcept {
        if(!valid)return 0;
        if(extent<=.5){
            if(wrapped<=.5)return wrapped<extent?2*t.at(wrapped*inv):0.f;
            const double d=1-wrapped;
            return d<extent?-2*t.at(d*inv):0.f;
        }
        if(extent<=1){
            const double d=1-wrapped;
            return 2*((wrapped<extent?t.at(wrapped*inv):0.f)-(d<extent?t.at(d*inv):0.f));
        }
        float result=0;
        for(double d=wrapped;d<extent;d+=1)result+=t.at(d*inv);
        for(double d=1-wrapped;d<extent;d+=1)result-=t.at(d*inv);
        return 2*result;
    }
};
inline float sawWith(const StepTable& t,double wrapped,double increment) noexcept{
    if(!(std::abs(increment)<.5))return 0;
    return float(2*wrapped-1)-EdgeLookup(t,increment).at(wrapped);
}
inline float pulseWith(const StepTable& t,double wrapped,double increment,double duty=.48) noexcept{
    if(!(std::abs(increment)<.5))return 0;
    const EdgeLookup edge(t,increment);
    return (wrapped<duty?1.f:-1.f)+edge.at(wrapped)-edge.at(wrap(wrapped-duty));
}
inline float saw(double wrapped,double increment) noexcept{
    if(!(std::abs(increment)<.5))return 0;
    return sawWith(table(),wrapped,increment);
}
inline float pulse(double wrapped,double increment,double duty=.48) noexcept{
    if(!(std::abs(increment)<.5))return 0;
    return pulseWith(table(),wrapped,increment,duty);
}
// Exact positive-rate specialization for normalized phase. Compute the
// reciprocal only if at least one edge contributes. Unroll the one/two
// period cases; higher pitches retain the complete reference loop.
inline float edgePositive(const StepTable& t,double phase,double extent,double inv) noexcept {
    const double opposite=1.-phase;
    if(extent<=.5){
        if(phase<=.5)return phase<extent?2*t.within(phase*inv):0.f;
        return opposite<extent?-2*t.within(opposite*inv):0.f;
    }
    if(extent<=1.){
        return 2*(t.within(phase*inv)-t.within(opposite*inv));
    }
    if(extent<=2.){
        // Same addition order as EdgeLookup's periodic loop.
        float result=t.within(phase*inv);
        if(phase+1.<extent)result+=t.within((phase+1.)*inv);
        result-=t.within(opposite*inv);
        if(opposite+1.<extent)result-=t.within((opposite+1.)*inv);
        return 2*result;
    }
    float result=0;
    for(double d=phase;d<extent;d+=1.)result+=t.within(d*inv);
    for(double d=opposite;d<extent;d+=1.)result-=t.within(d*inv);
    return 2*result;
}
template<bool Pulse>
inline float positiveWave(const StepTable& t,double phase,double step,double duty,double preparedInv=0.) noexcept {
    const double extent=t.radius*step;
    if constexpr(Pulse){
        const double delta=phase-duty;
        const double falling=delta<0?delta+1.:delta;
        const float raw=phase<duty?1.f:-1.f;
        if(extent<=.5&&phase>=extent&&1.-phase>=extent&&falling>=extent&&1.-falling>=extent)return raw;
        const double inv=preparedInv>0?preparedInv:1./step;
        return raw+edgePositive(t,phase,extent,inv)-edgePositive(t,falling,extent,inv);
    }else{
        const float raw=float(2*phase-1);
        if(extent<=.5&&phase>=extent&&1.-phase>=extent)return raw;
        return raw-edgePositive(t,phase,extent,preparedInv>0?preparedInv:1./step);
    }
}
// Positive-rate pulse common case: each raw/clean discontinuity's support
// is disjoint if 2*extent <= min(duty,1-duty). One correction lookup rather
// than two edge dispatches. Even when supports overlap, use a single scaled
// coordinate reciprocal and bounded nearest-phase correction; no edge cut.
inline float pulsePlateau(const StepTable& t,double phase,double step,double duty,double inv) noexcept {
    const double extent=t.radius*step;
    // Within either plateau, only its two bounding discontinuities are in
    // support if extent <= both plateau lengths. Their corrections point
    // toward the opposite level. When supports are disjoint use one lookup.
    const bool high=phase<duty;
    const double fromRise=high?phase:1.-phase;
    const double fromFall=high?duty-phase:phase-duty;
    const double near=(std::min)(fromRise,fromFall);
    const float raw=high?1.f:-1.f;
    if(near>=extent)return raw;
    const double scale=inv*StepTable::resolution,limit=double(t.points);
    const float sign=high?2.f:-2.f;
    if((std::max)(fromRise,fromFall)>=extent)
        return raw+sign*t.coordinate((std::min)(near*scale,limit));
    return (raw+sign*t.coordinate((std::min)(fromRise*scale,limit)))
               +sign*t.coordinate((std::min)(fromFall*scale,limit));
}
// The contiguous stack path is eligible only for plain, unwarped
// unscanned poly-unison. A separate generic path retains legacy stereo offset.
template<bool Pulse>
inline void renderStack(const StepTable& t,double* phases,const double* rates,const double* spreads,
                        const float* weights,const float* stereo,int count,double pitch,double detuneOffset,
                        double duty,float level,float width,
                        float& mid,float& side) noexcept{
    for(int i=0;i<count;++i){
        const double step=pitch*rates[i]*(1.+detuneOffset*spreads[i]);
        const double phase=wrap(phases[i]+step);
        phases[i]=phase;
        const float gain=level*weights[i];
        if(gain==0||!(std::abs(step)<.5))continue;
        const float enhanced=step>0&&(!Pulse||(duty>=0&&duty<1))?
            positiveWave<Pulse>(t,phase,step,duty):(Pulse?pulseWith(t,phase,step,duty):sawWith(t,phase,step));
        mid+=enhanced*gain;
        if(width>0)side+=enhanced*gain*width*stereo[i];
    }
}
// Rate ratios are shared across notes, so their reciprocals can be
// prepared once per frame (only while ratios actually change). Phase
// always uses the original pitch*ratio product. Reciprocal re-association
// affects table coordinates only, well below float interpolation precision.
template<bool Pulse>
inline void renderSharedStack(const StepTable& t,double* phases,const double* rates,const double* inverseRates,
                        const float* weights,const float* stereo,int count,double pitch,
                        double duty,float level,float width,float& mid,float& side) noexcept {
    const double inversePitch=1./pitch;
    for(int i=0;i<count;++i){
        const double step=pitch*rates[i];
        const double phase=wrap(phases[i]+step);phases[i]=phase;
        const float gain=level*weights[i];
        if(gain==0||!(std::abs(step)<.5))continue;
        const float enhanced=step>0&&(!Pulse||(duty>=0&&duty<1))?
            positiveWave<Pulse>(t,phase,step,duty,inversePitch*inverseRates[i]):
            (Pulse?pulseWith(t,phase,step,duty):sawWith(t,phase,step));
        mid+=enhanced*gain;
        if(width>0)side+=enhanced*gain*width*stereo[i];
    }
}
// A full pulse stack with disjoint corrections needs only the nearest
// adjacent edge, no second support test. Caller proves 2*maxExtent is
// below both plateau lengths. Other pitches/duties retain all edges.
inline void renderDisjointPulse16(const StepTable& t,double* phases,const double* rates,
                            const double* inverseRates,const float* weights,const float* stereo,
                            double pitch,double duty,float level,float width,float& mid,float& side) noexcept {
    const double inversePitch=1./pitch,limit=double(t.points);
    for(int i=0;i<16;++i){
        const double step=pitch*rates[i];
        double phase=phases[i]+step;
        phase-=double(phase>=1.);
        phases[i]=phase;
        const bool high=phase<duty;
        const double near=(std::min)(high?phase:1.-phase,std::abs(duty-phase));
        float wave=high?1.f:-1.f;
        const double scale=inversePitch*inverseRates[i]*StepTable::resolution;
        wave+=(high?2.f:-2.f)*t.coordinate((std::min)(near*scale,limit));
        const float m=wave*(level*weights[i]);
        mid+=m;
        if(width>0.f)side+=m*width*stereo[i];
    }
}
// Fixed-count, positive and normalized stack. All gains are active and
// all increments below Nyquist, as proven by the caller's ramp bound.
// For pulse the bound also proves each correction cannot reach beyond
// its adjacent plateau. More extreme pitch/duty uses renderSharedStack.
// This removes generic per-tap fallback checks on ARM and scalar targets.
template<bool Pulse>
inline void renderPositive16(const StepTable& t,double* phases,const double* rates,
                            const double* inverseRates,const float* weights,const float* stereo,
                            double pitch,double duty,float level,float width,float& mid,float& side) noexcept {
    const double invPitch=1./pitch;
    for(int i=0;i<16;++i){
        const double step=pitch*rates[i];
        double phase=phases[i]+step;
        if(phase>=1.)phase-=1.;
        phases[i]=phase;
        const float gain=level*weights[i];
        const double inv=invPitch*inverseRates[i];
        const float v=Pulse?pulsePlateau(t,phase,step,duty,inv):positiveWave<false>(t,phase,step,duty,inv);
        const float m=v*gain;
        mid+=m;
        if(width>0.f)side+=m*width*stereo[i];
    }
}
#if defined(__x86_64__) || defined(_M_X64)
void renderTriangle16Avx2(const RawTriangleRamp&,double*,const double*,const double*,const float*,const float*,double,double,float,float,float&,float&) noexcept;
void renderDisjointPulse16Avx2(const StepTable&,double* phases,const double* rates,const float* weights,
                     const float* stereo,double pitch,double duty,float level,float width,
                     float& mid,float& side) noexcept;
// Mode selection requires a full-stack upper extent proof; callers fall
// back to the generic renderer for unsupported cases.
void renderPreparedStack16Avx2(const StepTable&,double* phases,const double* rates,const double* inverseRates,
    const float* weights,const float* stereo,double pitch,double duty,float level,float width,
    int mode,float& mid,float& side) noexcept;
void renderAdjacentPreparedStack16Avx2(const StepTable&,double* phases,const double* rates,const double* inverseRates,
    const float* weights,const float* stereo,double pitch,double duty,float level,float width,
    int mode,float& mid,float& side) noexcept;
void renderStackAvx2(const StepTable&,double* phases,const double* rates,const float* weights,
                     const float* stereo,double pitch,double duty,float level,float width,
                     bool pulse,float& mid,float& side) noexcept;
#endif
}
