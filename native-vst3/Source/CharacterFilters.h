#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace infinity {
// TPT state-variable filters. Indices 0..6 belong to the original engine and
// remain untouched; new types start at 7 to preserve existing patch meanings.
struct CharacterFilter {
    static constexpr double pi=3.14159265358979323846;
    struct SVF {
        double s1=0,s2=0;
        std::array<double,3> next(double x,double g,double k) noexcept {
            const double bp=(s1+g*(x-s2))/(1+g*(g+k));
            const double lp=s2+g*bp;
            s1=2*bp-s1;s2=2*lp-s2;
            return {lp,bp,x-k*bp-lp};
        }
    };
    struct Settings {
        int mode=7;double cutoff=1000,resonance=.2,vowel=0,morph=0,sampleRate=96000,bassRetention=.25;
    };
    // A, E, I, O, U: three broad vocal resonances, continuously interpolated.
    static constexpr double vowels[5][3]={{800,1150,2800},{400,1600,2700},{350,1700,2700},{450,800,2830},{325,700,2530}};
    static double damping(const Settings& s) noexcept {return 1.41421356237-1.34*std::clamp(s.resonance,0.0,.95);}
    static double gFor(double frequency,const Settings& s) noexcept {return std::tan(pi*std::clamp(frequency,10.0,s.sampleRate*.4)/s.sampleRate);}
    static double formantFrequency(const Settings& s,int band) noexcept {
        const double vowel=std::clamp(s.vowel,0.0,4.0);const int a=int(vowel),b=std::min(4,a+1);
        return (vowels[a][band]+(vowels[b][band]-vowels[a][band])*(vowel-a))*std::clamp(s.cutoff/1000.0,.125,8.0);
    }
    static double formantDamping(const Settings& s) noexcept {return 1/(2+10*std::clamp(s.resonance/.95,0.0,1.0));}
    static double combFeedback(const Settings& s) noexcept {return .05+.88*std::clamp(s.resonance/.95,0.0,1.0);}
    static double delay(const Settings& s) noexcept {return std::clamp(s.sampleRate/std::max(20.0,s.cutoff),2.0,65534.0);}
    std::array<SVF,3> stages{};
    std::array<float,65536> comb{};unsigned write=0,filled=0;
    Settings coefficientKey{};bool coefficientsValid=false;
    double cachedG=0,cachedK=0,cachedFormantK=0,cachedDelay=0,cachedFeedback=0;std::array<double,3> cachedFormants{};
    void invalidateCoefficients() noexcept {coefficientsValid=false;}
    void reset() noexcept {stages={};write=filled=0;invalidateCoefficients();}
    void prepareCoefficients(const Settings& s) noexcept {
        if(coefficientsValid&&s.mode==coefficientKey.mode&&s.cutoff==coefficientKey.cutoff&&s.resonance==coefficientKey.resonance&&s.vowel==coefficientKey.vowel&&s.morph==coefficientKey.morph&&s.sampleRate==coefficientKey.sampleRate)return;
        coefficientKey=s;coefficientsValid=true;
        if(s.mode==11){cachedFormantK=formantDamping(s);for(int i=0;i<3;++i)cachedFormants[size_t(i)]=gFor(formantFrequency(s,i),s);}
        else if(s.mode==12||s.mode==13){cachedDelay=delay(s);cachedFeedback=combFeedback(s);}
        else{cachedG=gFor(s.cutoff,s);cachedK=damping(s);}
    }
    float process(float input,const Settings& s) noexcept {
        prepareCoefficients(s);
        return processPrepared(input,s,*this);
    }
    // Stereo channels share the settings and derived coefficients, but their
    // integrators and delay-ring state remain entirely independent.
    float processPrepared(float input,const Settings& s,const CharacterFilter& prepared) noexcept {
        const double g=prepared.cachedG,k=prepared.cachedK;
        if(s.mode==11){
            const double fk=prepared.cachedFormantK;double out=0;constexpr double weight[]{1,.7,.35};
            for(int i=0;i<3;++i)out+=weight[i]*fk*stages[size_t(i)].next(input,prepared.cachedFormants[size_t(i)],fk)[1];
            return float(out/1.35);
        }
        if(s.mode==12||s.mode==13){
            double read=double(write)-prepared.cachedDelay;if(read<0)read+=65536;
            const auto a=unsigned(read),b=(a+1)&65535u;
            const auto tap=[&](unsigned index){const auto distance=(write+65536-index)&65535u;return distance>0&&distance<=filled?comb[index]:0.f;};
            const double first=tap(a),wet=first+(tap(b)-first)*(read-a),feedback=prepared.cachedFeedback;
            const float out=float((1-feedback)*input+(s.mode==12?feedback:-feedback)*wet);
            comb[write]=std::abs(out)<1.e-20f?0:out;write=(write+1)&65535u;filled=std::min(65536u,filled+1);return out;
        }
        const auto v=stages[0].next(input,g,k);
        switch(s.mode){
            case 7:return float(v[0]+v[2]);
            case 8:return float(v[0]+v[2]-k*v[1]);
            case 9:return float(stages[1].next(v[2],g,1.41421356237)[2]);
            case 10:return float(k*1.41421356237*stages[1].next(v[1],g,1.41421356237)[1]);
            case 14:{const double m=std::clamp(s.morph,0.0,1.0)*2;return float(m<1?v[0]*(1-m)+k*v[1]*m:k*v[1]*(2-m)+v[2]*(m-1));}
            default:return float(v[0]);
        }
    }
    // Exact small-signal response of the new linear models, shared with UI.
    static std::complex<double> response(double frequency,const Settings& s) {
        using C=std::complex<double>;const C j{0,1};
        const auto svf=[&](double centre,double k){const C z=j*std::tan(pi*frequency/s.sampleRate)/gFor(centre,s);const C den=1.0+k*z+z*z;return std::array<C,3>{1.0/den,z/den,z*z/den};};
        const double k=damping(s);const auto v=svf(s.cutoff,k);
        if(s.mode==11){C out=0;const double fk=formantDamping(s);constexpr double weight[]{1,.7,.35};for(int i=0;i<3;++i)out+=weight[i]*fk*svf(formantFrequency(s,i),fk)[1];return out/1.35;}
        if(s.mode==12||s.mode==13){const double d=delay(s),whole=std::floor(d),fraction=d-whole,fb=combFeedback(s);const C delayed=std::exp(-j*2.0*pi*frequency*whole/s.sampleRate)*((1-fraction)+fraction*std::exp(-j*2.0*pi*frequency/s.sampleRate));return (1-fb)/(1.0-(s.mode==12?fb:-fb)*delayed);}
        switch(s.mode){
            case 0:{const double a=1-std::exp(-2*pi*s.cutoff/s.sampleRate);return (1+.7*s.resonance)*a/(1.0-(1-a)*std::exp(-j*2.0*pi*frequency/s.sampleRate));}
            case 1:return v[0];case 2:return v[2];case 3:return v[1];case 4:return v[0]*svf(s.cutoff,1.41421356237)[0];
            case 5:case 6:{
                // Linearise the actual trapezoidal poles and feedback loop at
                // zero signal; drive remains amplitude-dependent in the audio.
                const C z=std::exp(-j*2.0*pi*frequency/s.sampleRate);
                const auto pole=[&](double c){return c*(1.0+z)/(1.0+(2*c-1.0)*z);};
                const double g=std::tan(pi*s.cutoff/(s.sampleRate*(s.mode==6?1.15:1.0)));
                const C h=pole(g/(1+g));
                if(s.mode==5){const double feedback=4.0f*float(std::clamp(s.resonance,0.0,.95));const C h4=h*h*h*h;return h4*(1+feedback*s.bassRetention)/(1.0+feedback*h4);}
                const double feedback=4.2f*std::pow(std::clamp(float(s.resonance)/.95f,0.f,1.f),1.25f);
                const C h3=pole(2*g/(1+2*g))*h*h,h4=h3*h;
                return (double(.65f)*h4+double(.35f)*h3)*(1+.5f*feedback)/(1.0+feedback*h4);
            }
            case 7:return v[0]+v[2];case 8:return v[0]+v[2]-k*v[1];
            case 9:return v[2]*svf(s.cutoff,1.41421356237)[2];case 10:return k*1.41421356237*v[1]*svf(s.cutoff,1.41421356237)[1];
            case 14:{const double m=std::clamp(s.morph,0.0,1.0)*2;return m<1?v[0]*(1-m)+k*v[1]*m:k*v[1]*(2-m)+v[2]*(m-1);}
            default:return v[0];
        }
    }
};
}
