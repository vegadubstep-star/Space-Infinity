#pragma once
#include "ManualUnison.h"
#include "WarmEnsembleProbe.h"
#include "CircuitVoicing.h"
#include <array>
#include <algorithm>
#include <numeric>

namespace infinity {
// The exact old block preparation. Pure parameter-derived coefficients;
// oscillator phases, rate ramp, DSP histories and all audio-rate modulation
// stay outside the cache. Store only two banks, independent of note count.
struct StackGeometry {
    int total=0;
    float normalisation=1,spreadPower=0;
    std::array<float,128> weights{};
    std::array<double,128> spread{};
    std::array<float,128> stereoSpread{};
};
struct StackGeometryCache {
    struct Key {
        int count=0,groups=0,probe=0,oscillator=0;
        bool manual=false,ensemble=false,soft=false,voiced=false;
        float blend=0,settingsBlend=0;
        bool operator==(const Key& k)const noexcept {
            return count==k.count&&groups==k.groups&&probe==k.probe&&oscillator==k.oscillator&&
                manual==k.manual&&ensemble==k.ensemble&&soft==k.soft&&voiced==k.voiced&&
                blend==k.blend&&settingsBlend==k.settingsBlend;
        }
    };
    Key key{};
    bool valid=false;
    StackGeometry data{};
    static StackGeometry calculate(const Key& k,const UnisonSettings& settings) noexcept {
        StackGeometry geometry;
        const int count=k.count;
        const float blend=k.blend;
        const int centres=count==1?1:count%2==0?2:1;
        geometry.normalisation=centres+(count-centres)*blend;
        if(k.manual){geometry.normalisation=0;for(int i=0;i<count;++i)geometry.normalisation+=settings.weight(i,count);geometry.normalisation*=k.groups;}
        geometry.normalisation=std::max(.00001f,geometry.normalisation);
        geometry.total=count*(k.manual?k.groups:1);
        for(int i=0;i<geometry.total;++i){
            const int local=i%count;const bool centre=std::abs(2*local-(count-1))<=1;
            geometry.weights[size_t(i)]=k.manual?settings.weight(local,count):(centre?1.f:blend);
            geometry.spread[size_t(i)]=count==1?0.:2.*double(local)/double(count-1)-1.;
            geometry.stereoSpread[size_t(i)]=count==1?0.f:2.f*float(local)/float(count-1)-1.f;
        }
        if(k.ensemble&&count>1){
            geometry.normalisation=float(k.manual?k.groups:1);
            for(int tap=0;tap<geometry.total;++tap){
                const int local=EnsembleUnison::tapForSlot(tap%count,count);
                geometry.weights[size_t(tap)]=k.probe?WarmEnsembleProbe::weight(local,count,blend,k.probe):EnsembleUnison::weight(local,count,blend);
                geometry.spread[size_t(tap)]=EnsembleUnison::position(local,count);
                if(count==2&&k.oscillator!=0)geometry.spread[size_t(tap)]*=-1;
                geometry.stereoSpread[size_t(tap)]=k.probe?WarmEnsembleProbe::stereo(local,count,k.oscillator,blend,k.probe):EnsembleUnison::stereo(local,count,k.oscillator);
            }
        }
        if(k.soft&&!k.ensemble&&geometry.total>2){
            const float originalWeight=std::accumulate(geometry.weights.begin(),geometry.weights.begin()+geometry.total,0.f);
            float adjustedWeight=0;
            for(int tap=0;tap<geometry.total;++tap){
                const auto i=size_t(tap);const float spread=geometry.stereoSpread[i];
                geometry.weights[i]*=1.f-.45f*spread*spread;
                geometry.stereoSpread[i]=spread*(1.35f-.35f*std::abs(spread));
                adjustedWeight+=geometry.weights[i];
            }
            if(originalWeight>0)geometry.normalisation*=adjustedWeight/originalWeight;
        }
        if(k.voiced){
            geometry.normalisation/=unisonBodyGain(geometry.weights.data(),geometry.total);
            double power=0,spreadPower=0;
            for(int i=0;i<geometry.total;++i){const double square=geometry.weights[size_t(i)]*geometry.weights[size_t(i)];power+=square;spreadPower+=square*geometry.stereoSpread[size_t(i)]*geometry.stereoSpread[size_t(i)];}
            geometry.spreadPower=float(spreadPower/std::max(1.e-20,power));
        }
        return geometry;
    }
    const StackGeometry& get(const Key& k,const UnisonSettings& settings) noexcept {
        if(!valid||!(key==k)){data=calculate(k,settings);key=k;valid=true;}
        return data;
    }
};
struct StackGeometryBank {
    std::array<StackGeometryCache,2> caches;
    size_t size() const noexcept {return caches.size();}
    const StackGeometry& operator[](size_t i) const noexcept {return caches[i].data;}
};

}
