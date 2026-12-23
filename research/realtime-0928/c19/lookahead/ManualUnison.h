#pragma once
#include <cmath>
#include <array>
#include <algorithm>
namespace infinity {
// Independent distributions implementing the qualitative behavior documented by
// Xfer. The manual does not disclose Serum's numerical transfer curves.
struct UnisonSettings {
    int mode=0,stack=0;float amount=0,range=36,blend=.75f;
    int groups()const{return stack==0?1:stack<=3?stack+1:stack<=6?1+2*(stack-3):1;}
    float semitones(int group,bool centre)const {if(stack>=7)return centre?(stack==7?-12.0f:-24.0f):0.0f;if(stack<=3)return float(group*12);return group==0?0:float((group+1)/2*12-(group%2?5:0));}
    double ratio(int voice,int count,int group)const {
        const bool centre=std::abs(2*voice-(count-1))<=1;
        double x=count==1?0:2.0*voice/(count-1)-1;
        if(mode==1)x=.35*x+.65*x*x*x;
        else if(mode==2)x=std::copysign(std::expm1(2*std::abs(x))/std::expm1(2.0),x);
        else if(mode==3)x*=x<0?1:2.0/3;
        else if(mode==4){const unsigned pair=unsigned(std::min(voice,count-1-voice)+1);const unsigned hash=pair*747796405u+unsigned(count)*2891336453u;const double variation=.2+.8*double((hash^(hash>>16))&65535)/65535; x*=variation;}
        const double cents=amount*range;
        const double spread=mode==0?1+x*(std::exp2(cents/1200)-1):std::exp2(x*cents/1200);
        return spread*std::exp2(semitones(group,centre)/12.0);
    }
    float weight(int voice,int count)const {if(count<=2)return 1;const bool centre=std::abs(2*voice-(count-1))<=1;return centre?(blend<=.75f?1:(1-blend)/.25f):(blend<.75f?blend/.75f:1);}
};

// The centre carries the fundamental through the beat cycle. The outer
// voices use reciprocal ratios and start at different phases on each side.
struct EnsembleUnison {
    static int centres(int count) noexcept { return count<=2||count%2!=0?1:2; }

    static bool isCentre(int tap,int count) noexcept {
        return count==2 ? tap==0 : std::abs(2*tap-(count-1))<=1;
    }

    static int tapForSlot(int slot,int count) noexcept {
        const int firstCentre=(count-1)/2;
        if(slot<centres(count))return firstCentre+slot;
        const int outer=slot-centres(count);
        return outer<firstCentre?outer:outer+centres(count);
    }

    static double position(int tap,int count) noexcept {
        if(isCentre(tap,count))return 0;
        if(count==2)return 1;
        const int distance=std::min(tap,count-1-tap);
        const double extent=1.-double(distance)/double((count-centres(count))/2);
        return tap<count/2?-extent:extent;
    }

    static double ratio(const UnisonSettings& settings,int tap,int count,int group,int oscillator) {
        double x=position(tap,count);
        if(count==2&&oscillator!=0)x=-x;
        switch(settings.mode){
            case 1:x*=.41+.59*x*x;break;
            case 2:x*=.26+.74*x*x;break;
            case 3:x*=.62+.38*std::abs(x);break;
            case 4:{
                const auto pair=unsigned(std::min(tap,count-1-tap)+1);
                const auto hash=(pair*747796405u+unsigned(count)*2891336453u)^
                                (unsigned(oscillator)*2246822519u);
                x*=.55+.45*double((hash^(hash>>16))&65535u)/65535.;
                break;
            }
            default:break;
        }
        const double amount=settings.amount;
        const double cents=settings.range*amount*(.28+.72*amount);
        return std::exp2((settings.semitones(group,isCentre(tap,count))*100.+cents*x)/1200.);
    }

    static float weight(int tap,int count,float blend) noexcept {
        if(count==1)return 1;
        const int centreCount=centres(count);
        const float centreShare=1.f-.46f*blend;
        return isCentre(tap,count)?centreShare/float(centreCount)
                                 :(1.f-centreShare)/float(count-centreCount);
    }

    static float stereo(int tap,int count,int oscillator) noexcept {
        const double x=position(tap,count);
        if(count==2)return tap==0?0:(oscillator==0?1.f:-1.f);
        return float(x*(1.17-.17*std::abs(x)));
    }

    static double phaseOffset(int tap,int count,int group,int oscillator,float randomness,double randomUnit) noexcept {
        if(isCentre(tap,count))return 0;
        const double x=position(tap,count);
        const double direction=(oscillator+group)%2==0?1.:-1.;
        const double angle=.16+.12*std::abs(x);
        return direction*std::copysign(angle,x)+.048*randomness*randomUnit;
    }
};

// Pitch ratios are shared by all held notes. Ramp them once at the internal
// sample rate, and retain their exact values at rest.
struct UnisonRateRamp {
    using Rates = std::array<double, 128>;
    Rates rates{}, logarithms{};
    void reset() noexcept { topology = -1; }
    // Conservative boundary: all currently interpolated tap LODs clamp to
    // zero below this increment. Endpoints bound the entire linear log ramp.
    double topMipRateLimit() const noexcept { return topMipLimit; }
    bool settled() const noexcept { return remaining==0; }

    void prepare(const Rates& next, int count, int newTopology, int samples) {
        if (topology != newTopology) {
            topology = newTopology;
            remaining = 0;
            target = rates = next;
            double bound=-1.e30;
            for (int tap = 0; tap < count; ++tap){
                logarithms[tap] = targetLogs[tap] = std::log2(next[tap]);
                bound=std::max(bound,targetLogs[tap]);
            }
            targetTopMipLimit=topMipLimit=mipLimit(bound);
            return;
        }
        if (std::equal(next.begin(), next.begin() + count, target.begin())) return;

        remaining = samples;
        double bound=-1.e30,targetBound=-1.e30;
        for (int tap = 0; tap < count; ++tap) {
            target[tap] = next[tap];
            targetLogs[tap] = std::log2(next[tap]);
            rateStep[tap] = (target[tap] - rates[tap]) / samples;
            logStep[tap] = (targetLogs[tap] - logarithms[tap]) / samples;
            bound=std::max(bound,std::max(logarithms[tap],targetLogs[tap]));
            targetBound=std::max(targetBound,targetLogs[tap]);
        }
        topMipLimit=mipLimit(bound);
        targetTopMipLimit=mipLimit(targetBound);
    }

    void advance(int count) {
        if (remaining == 0) return;
        if (--remaining == 0) {
            rates = target;
            logarithms = targetLogs;
            topMipLimit=targetTopMipLimit;
            return;
        }
        for (int tap = 0; tap < count; ++tap) {
            rates[tap] += rateStep[tap];
            logarithms[tap] += logStep[tap];
        }
    }

private:
    // Margin covers roundoff in logarithm evaluation and linear log ramps.
    static double mipLimit(double maximumLog) noexcept {
        return std::exp2(-maximumLog-1.e-8)/1024.;
    }
    double topMipLimit=0,targetTopMipLimit=0;
    Rates target{}, targetLogs{}, rateStep{}, logStep{};
    int topology = -1, remaining = 0;
};

// Exact block-level target memoization. A detune move invalidates only the
// affected oscillator. Rebuilding the curve on each small modulation chunk
// otherwise repeats exp2/expm1 work even on a sustained unchanged chord.
struct UnisonTargetCache {
    using Key = std::array<double,9>;
    using Rates = UnisonRateRamp::Rates;
    Key key{};
    Rates rates{};
    bool valid=false;
    template<class Generate>
    const Rates& get(const Key& next,Generate&& generate) {
        if(!valid||key!=next){rates={};generate(rates);key=next;valid=true;}
        return rates;
    }
};
struct UnisonTopologyFade {
    void apply(int next, float beforeMid, float beforeSide, float& mid, float& side,
               int length, float inverseLength) {
        const float currentMid = mid - beforeMid, currentSide = side - beforeSide;
        if (next != topology) {
            if (topology >= 0) {
                offsetMid = previousMid - currentMid;
                offsetSide = previousSide - currentSide;
                remaining = length;
            }
            topology = next;
        }
        if (remaining > 0) {
            const float position = float(remaining) * inverseLength;
            const float gain = remaining == length ? 1.f : position * position;
            mid += offsetMid * gain;
            side += offsetSide * gain;
            --remaining;
        }
        previousMid = mid - beforeMid;
        previousSide = side - beforeSide;
    }

private:
    int topology = -1, remaining = 0;
    float previousMid = 0, previousSide = 0, offsetMid = 0, offsetSide = 0;
};
}

