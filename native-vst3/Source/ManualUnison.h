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

// Pitch ratios are shared by all held notes. Ramp them once at the internal
// sample rate, and retain their exact values at rest.
struct UnisonRateRamp {
    using Rates = std::array<double, 128>;
    Rates rates{}, logarithms{};
    void reset() noexcept { topology = -1; }

    void prepare(const Rates& next, int count, int newTopology, int samples) {
        if (topology != newTopology) {
            topology = newTopology;
            remaining = 0;
            target = rates = next;
            for (int tap = 0; tap < count; ++tap)
                logarithms[tap] = targetLogs[tap] = std::log2(next[tap]);
            return;
        }
        if (std::equal(next.begin(), next.begin() + count, target.begin())) return;

        remaining = samples;
        for (int tap = 0; tap < count; ++tap) {
            target[tap] = next[tap];
            targetLogs[tap] = std::log2(next[tap]);
            rateStep[tap] = (target[tap] - rates[tap]) / samples;
            logStep[tap] = (targetLogs[tap] - logarithms[tap]) / samples;
        }
    }

    void advance(int count) {
        if (remaining == 0) return;
        if (--remaining == 0) {
            rates = target;
            logarithms = targetLogs;
            return;
        }
        for (int tap = 0; tap < count; ++tap) {
            rates[tap] += rateStep[tap];
            logarithms[tap] += logStep[tap];
        }
    }

private:
    Rates target{}, targetLogs{}, rateStep{}, logStep{};
    int topology = -1, remaining = 0;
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
