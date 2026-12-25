#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

// Four trapezoidal one-pole stages with an implicitly solved nonlinear
// resonance loop. All state belongs to the voice; process() allocates nothing.
class AnalogueLadder {
public:
    struct Coefficients {
        double g=0,feedback=0,a=0,inputScale=1,inverseDrive=1;
        double previousCoefficient=-1;
        float previousResonance=-1,previousDrive=-1,previousBass=-1;
        void update(double coefficient,float resonance,float drive,float bassRetention) noexcept {
            if(coefficient!=previousCoefficient){
                previousCoefficient=coefficient;
                g=std::clamp(double(coefficient),0.0,0.9999);a=g*g*g*g;
            }
            if(resonance!=previousResonance||bassRetention!=previousBass){
                previousResonance=resonance;previousBass=bassRetention;
                feedback=4.0f*std::clamp(resonance,0.0f,0.95f);
                inputScale=1.0f+feedback*bassRetention;
            }
            if(drive!=previousDrive){previousDrive=drive;inverseDrive=1.0f/std::max(0.25f,drive);}
        }
    };
    const Coefficients& prepare(double coefficient,float resonance,float drive,float bassRetention=.25f) noexcept {
        coefficients.update(coefficient,resonance,drive,bassRetention);return coefficients;
    }
    float process(float input,double coefficient,float resonance,float drive,float bassRetention=.25f,double residualTolerance=1.e-12) noexcept {
        return processPrepared(input,prepare(coefficient,resonance,drive,bassRetention),residualTolerance);
    }
    float processPrepared(float input,const Coefficients& c,double residualTolerance=1.e-12) noexcept {
        const double g=c.g,feedback=c.feedback,a=c.a,inverseDrive=c.inverseDrive;
        const double history=(1.0f-g)*(state[3]+g*(state[2]+g*(state[1]+g*state[0])));
        const double drivenInput=input*c.inputScale;
        double lower=-inverseDrive,upper=inverseDrive;
        double estimate=feedback==0.0?std::tanh(drivenInput/inverseDrive)*inverseDrive:std::clamp(previousInput,lower,upper);
        for(int iteration=0;feedback!=0.0&&iteration<8;++iteration){
            const double saturated=std::tanh((drivenInput-feedback*(a*estimate+history))/inverseDrive);
            const double residual=estimate-saturated*inverseDrive;
            if(std::abs(residual)<residualTolerance)break;
            if(residual>0.0f)upper=estimate;else lower=estimate;
            const double derivative=1.0f+feedback*a*(1.0f-saturated*saturated);
            const double candidate=estimate-residual/derivative;
            estimate=candidate>lower&&candidate<upper?candidate:0.5f*(lower+upper);
        }
        previousInput=estimate;
        double output=estimate;
        for(auto& memory:state){
            const double stage=g*output+(1.0f-g)*memory;
            memory=2.0f*stage-memory;
            output=stage;
        }
        return output;
    }
    void reset() noexcept {state={};previousInput=0.0f;coefficients={};}
private:
    std::array<double,4> state{};
    double previousInput=0.0;
    Coefficients coefficients{};
};

// Acid-voiced four-stage TPT loop: a faster first pole and a third/fourth
// output tap expose the moving resonant peak. This is an authored response,
// not a component-exact TB-303 circuit. Internal headroom keeps the resonance
// from disappearing when a full-scale oscillator enters the nonlinear loop.
class AcidResonantFilter {
public:
    struct Coefficients {
        std::array<double,4> poles{};
        double previousG=-1,feedback=0,inverseDrive=1,a=0;
        float previousResonance=-1,previousDrive=-1;
        void update(double g,float resonance,float drive) noexcept {
            if(g!=previousG){
                previousG=g;const double first=2.0*g/(1+2.0*g),other=g/(1+g);
                poles={first,other,other,other};a=1;
                for(double pole:poles)a*=pole;
            }
            if(resonance!=previousResonance){previousResonance=resonance;feedback=4.2f*std::pow(std::clamp(resonance/0.95f,0.0f,1.0f),1.25f);}
            if(drive!=previousDrive){previousDrive=drive;inverseDrive=1/(1+1.5f*std::clamp(drive,0.0f,1.0f));}
        }
    };
    const Coefficients& prepare(double g,float resonance,float drive) noexcept {
        coefficients.update(g,resonance,drive);return coefficients;
    }
    float process(float input,double g,float resonance,float drive) noexcept {
        return processPrepared(input,prepare(g,resonance,drive));
    }
    float processPrepared(float input,const Coefficients& prepared) noexcept {
        const auto& c=prepared.poles;
        const double a=prepared.a,feedback=prepared.feedback,inverseDrive=prepared.inverseDrive;
        double history=0;
        for(size_t i=0;i<4;++i)history=c[i]*history+(1-c[i])*state[i];
        constexpr float headroom=.18f;
        const double source=input*headroom*(1+.5f*feedback);
        double lower=-inverseDrive,upper=inverseDrive,estimate=feedback==0.0?inverseDrive*std::tanh(source/inverseDrive):std::clamp(previousInput,lower,upper);
        for(int i=0;feedback!=0.0&&i<8;++i){
            const double t=std::tanh((source-feedback*(a*estimate+history))/inverseDrive);
            const double error=estimate-inverseDrive*t;
            if(std::abs(error)<1e-12)break;
            if(error>0)upper=estimate;else lower=estimate;
            const double next=estimate-error/(1+feedback*a*(1-t*t));
            estimate=next>lower&&next<upper?next:(lower+upper)*.5f;
        }
        previousInput=estimate;double output=estimate,third=0;
        for(size_t i=0;i<4;++i){const double y=c[i]*output+(1-c[i])*state[i];state[i]=2*y-state[i];output=y;if(i==2)third=y;}
        return (.65f*output+.35f*third)/headroom;
    }
    void reset() noexcept {state={};previousInput=0;}
    void invalidateCoefficients() noexcept {coefficients.previousG=-1;coefficients.previousResonance=coefficients.previousDrive=-1;}
private:
    std::array<double,4> state{};double previousInput=0;
    Coefficients coefficients{};
};

// Deterministic per-voice drift avoids a shared random generator on the audio thread.
class AnalogueDrift {
public:
    void reset(uint32_t seed) noexcept {
        rng=seed==0?1:seed;
        position={random(),random()};
        destination=position;
        remaining=0;
    }
    std::array<float,2> next(float slew,int interval) noexcept {
        if(--remaining<=0){
            destination={random(),random()};
            remaining=interval;
        }
        for(size_t i=0;i<position.size();++i)
            position[i]+=slew*(destination[i]-position[i]);
        return position;
    }
    float random() noexcept {
        rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
        return float(rng>>8)*(2.0f/16777215.0f)-1.0f;
    }
private:
    uint32_t rng=1;
    std::array<float,2> position{},destination{};
    int remaining=0;
};

inline float analoguePolyBlep(double phase,double increment) noexcept {
    const float t=float(phase-std::floor(phase));
    const float dt=std::clamp(float(std::abs(increment)),0.0000001f,0.49f);
    if(t<dt){
        const float x=t/dt;
        return x+x-x*x-1.0f;
    }
    if(t>1.0f-dt){
        const float x=(t-1.0f)/dt;
        return x*x+x+x+1.0f;
    }
    return 0.0f;
}

inline void advanceTimedEnvelope(float& level,bool& decaying,float& releaseStart,bool released,
    float attackStep,float decayStep,float sustain,float releaseSamples) noexcept {
    if(released){
        if(releaseStart<0.0f)releaseStart=level;
        level=releaseSamples<=0.0f?0.0f:std::max(0.0f,level-releaseStart/std::max(1.0f,releaseSamples));
    }else if(!decaying){
        level=std::min(1.0f,level+attackStep);
        decaying=level>=1.0f;
    }else{
        const float step=std::max(0.0f,1.0f-sustain)*decayStep;
        level+=std::clamp(sustain-level,-step,step);
    }
}

// Finite-duration capacitor-style curves, with exact endpoints even at short times.
struct AnalogueEnvelope {
    double phase=0,sustainRate=0;float level=0,releaseLevel=0,decayLevel=1,sustainSlew=0;int stage=0;
    float cachedCurve=std::numeric_limits<float>::infinity();double cachedK=0,cachedDenominator=1;
    double recurrencePhase=-1,recurrenceStep=-1,recurrenceFactor=1,recurrenceValue=1;int recurrenceSamples=64;
    static float charge(double t,float curve=0) noexcept {const double k=4+8*curve;t=std::clamp(t,0.0,1.0);return std::abs(k)<.00001?float(t):float(-std::expm1(-k*t)/(-std::expm1(-k)));}
    // The denominator depends on the curve, not on the sample. Keep precisely
    // the same arithmetic for the moving numerator; automation invalidates the
    // cache immediately and the envelope shape/timing remains unchanged.
    float cachedCharge(double t,float curve) noexcept {
        if(curve!=cachedCurve){cachedCurve=curve;cachedK=4+8*curve;cachedDenominator=-std::expm1(-cachedK);}
        t=std::clamp(t,0.0,1.0);return std::abs(cachedK)<.00001?float(t):float(-std::expm1(-cachedK*t)/cachedDenominator);
    }
    // The same exponential segment, advanced by multiplication. Re-anchor in
    // double precision every 64 samples and immediately on any rate/curve edit.
    // Long releases no longer need an expm1 per voice per oversampled sample.
    float advanceCharge(double t,float curve,double step) noexcept {
        const bool changed=curve!=cachedCurve;
        if(changed){cachedCurve=curve;cachedK=4+8*curve;cachedDenominator=-std::expm1(-cachedK);}
        t=std::clamp(t,0.,1.);
        if(std::abs(cachedK)<.00001)return float(t);
        if(changed||step!=recurrenceStep||++recurrenceSamples>=64||std::abs(t-recurrencePhase-step)>1.e-12){
            recurrenceValue=std::exp(-cachedK*t);recurrenceFactor=std::exp(-cachedK*step);recurrenceStep=step;recurrenceSamples=0;
        }else recurrenceValue*=recurrenceFactor;
        recurrencePhase=t;return float((1-recurrenceValue)/cachedDenominator);
    }
    struct PreparedTimes {
        double attackStep=1,decayStep=1,releaseStep=1,holdStep=1;
        bool hasHold=false;
        static PreparedTimes make(double sr,float attack,float decay,float release,float hold) noexcept {
            const auto step=[sr](float seconds){return 1/std::max(1.0,double(seconds)*sr);};
            return {step(attack),step(decay),step(release),step(hold),hold>0};
        }
    };
    template<class Steps>
    float advance(bool released,double sr,float sustain,bool hasHold,float attackCurve,float decayCurve,float releaseCurve,const Steps& steps) noexcept {
        if(released&&stage!=3){stage=3;phase=0;releaseLevel=level;}
        if(stage==3){const double step=steps(3);phase+=step;if(phase>=1){level=0;return level;}level=releaseLevel*(1-advanceCharge(phase,releaseCurve,step));}
        else if(stage==0){const double step=steps(0);phase+=step;level=advanceCharge(phase,attackCurve,step);if(phase>=1){level=1;stage=hasHold?4:1;phase=0;decayLevel=1;}}
        else if(stage==4){level=1;phase+=steps(4);if(phase>=1){stage=1;phase=0;}}
        else if(stage==1){const double step=steps(1);phase+=step;level=sustain+(decayLevel-sustain)*(1-advanceCharge(phase,decayCurve,step));if(phase>=1){stage=2;level=sustain;}}
        else {if(sustainRate!=sr){sustainRate=sr;sustainSlew=float(-std::expm1(-1/(std::max(1.0,sr)*.001)));}level+=sustainSlew*(sustain-level);}
        return level;
    }
    float next(bool released,double sr,float attack,float decay,float sustain,float release,float hold=0,float attackCurve=0,float decayCurve=0,float releaseCurve=0) noexcept {
        const auto steps=[&](int stage){const float seconds=stage==0?attack:stage==1?decay:stage==3?release:hold;return 1/std::max(1.0,double(seconds)*sr);};
        return advance(released,sr,sustain,hold>0,attackCurve,decayCurve,releaseCurve,steps);
    }
    float nextPrepared(bool released,double sr,float sustain,float attackCurve,float decayCurve,float releaseCurve,const PreparedTimes& t) noexcept {
        const auto steps=[&](int stage){return stage==0?t.attackStep:stage==1?t.decayStep:stage==3?t.releaseStep:t.holdStep;};
        return advance(released,sr,sustain,t.hasHold,attackCurve,decayCurve,releaseCurve,steps);
    }
};
struct VoiceCalibration {
    float tuneA=0,tuneB=0,cutoff=0,timing=0,gain=0;
    static VoiceCalibration forVoice(int index) noexcept {
        AnalogueDrift random;random.reset(0x75a37du+uint32_t(index)*9719u);
        return {random.random(),random.random(),random.random(),random.random(),random.random()};
    }
};

// Independent, bounded VCA/colour model. A short feedback memory provides
// rate-dependent colour; it is not a measured recreation of a specific circuit.
struct AnalogueColourSettings {
    float gain=1,bias=0,centre=0,normalisation=1,memory=0,memorySlew=1,dcCoefficient=0,wet=0,shapeWet=1;
    bool active=false,distort=false;
    static AnalogueColourSettings make(float drive,float asymmetry,float memory,float coupling,double sr) noexcept {
        AnalogueColourSettings s;s.active=drive>0||asymmetry>0||memory>0||coupling>0;if(!s.active)return s;
        s.gain=1+9*drive;s.bias=.12f*asymmetry;s.centre=std::tanh(s.bias*s.gain);s.normalisation=1/std::max(.1f,s.gain*(1-s.centre*s.centre));
        s.distort=drive>0||asymmetry>0;s.memory=.15f*memory;s.memorySlew=float(1-std::exp(-1/(sr*(.0004+.002*memory))));
        s.dcCoefficient=float(std::exp(-6.283185307179586*(2+18*coupling)/sr));s.wet=std::max({drive,asymmetry,memory,coupling});return s;
    }
    static AnalogueColourSettings voltage(float drive,float asymmetry,float memory,float coupling,double sr,float range) noexcept {
        AnalogueColourSettings s;s.active=drive>0||asymmetry>0||memory>0||coupling>0;if(!s.active)return s;
        const float vintage=std::max(0.0f,std::min(1.0f,range-1));s.gain=1+(3+5*vintage)*drive;s.bias=(.04f+.06f*vintage)*asymmetry;s.centre=std::tanh(s.bias*s.gain);s.normalisation=1/std::tanh(s.gain);
        s.distort=drive>0||asymmetry>0;s.shapeWet=std::sqrt(std::max(drive,asymmetry));s.memory=(.08f+.10f*vintage)*memory;s.memorySlew=float(1-std::exp(-1/(sr*(.0006+.003*memory))));s.dcCoefficient=float(std::exp(-6.283185307179586*(2+(6+12*vintage)*coupling)/sr));s.wet=std::max({drive,asymmetry,memory,coupling});return s;
    }
};
struct AnalogueColour {
    std::array<float,2> memory{},input{},output{};
    float process(float x,const AnalogueColourSettings& s,int channel) noexcept {
        if(!s.active)return x;const auto ch=size_t(channel);memory[ch]+=s.memorySlew*(x+s.memory*memory[ch]-memory[ch]);
        const float fed=(x+s.memory*memory[ch])*(1-s.memory);
        float shaped=fed;if(s.distort){const float saturated=(std::tanh((fed+s.bias)*s.gain)-s.centre)*s.normalisation;shaped=s.shapeWet>=1?saturated:fed+s.shapeWet*(saturated-fed);}
        const float ac=shaped-input[ch]+s.dcCoefficient*output[ch];input[ch]=shaped;output[ch]=ac;
        return shaped+s.wet*(ac-shaped);
    }
};
// Double integrator state preserves low-cutoff accuracy at 4x internal rates.
inline std::array<float,3> analogueSvf(float input,double g,double damping,double* state) noexcept {
    const double band=(state[0]+g*(double(input)-state[1]))/(1+g*(g+damping));
    const double low=state[1]+g*band;
    state[0]=2*band-state[0];state[1]=2*low-state[1];
    return {float(low),float(double(input)-damping*band-low),float(band)};
}


// Prepared linear TPT state-variable filter. The same denominator is shared
// by mid/side and reused on held notes instead of dividing per channel.
struct PreparedAnalogueSvf {
    double g=0,damping=0,reciprocal=1;
    double previousG=-1,previousDamping=-1;
    void prepare(double nextG,double nextDamping) noexcept {
        if(nextG==previousG&&nextDamping==previousDamping)return;
        previousG=g=nextG;previousDamping=damping=nextDamping;
        reciprocal=1/(1+g*(g+damping));
    }
    std::array<float,3> process(float input,double* state)const noexcept {
        const double band=(state[0]+g*(double(input)-state[1]))*reciprocal;
        const double low=state[1]+g*band;
        state[0]=2*band-state[0];state[1]=2*low-state[1];
        return {float(low),float(double(input)-damping*band-low),float(band)};
    }
};

// Slow analogue drift normally spans only a few cents. The fifth-order
// exponential is bounded to +/- 150 cents; larger values take the libm path.
// There is no control-rate stepping, quantisation or loss of pitch motion.
inline double finePitchRatio(double octaves) noexcept {
    if(octaves==0.)return 1.;
    if(std::abs(octaves)>.125||!std::isfinite(octaves))return std::exp2(octaves);
    const double x=octaves*.69314718055994530942;
    return 1+x*(1+x*(.5+x*(1./6+x*(1./24+x*(1./120)))));
}

