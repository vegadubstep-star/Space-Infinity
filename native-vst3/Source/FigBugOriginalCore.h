#pragma once
// Standalone compatibility facade around the actual pinned upstream Gin
// WTOscillator and VoicedStereoOscillator. Their render/unison code is included
// verbatim, not reconstructed. Only dependency and table storage adapters here.
// Not a JUCE plugin or APVTS change; run the original engine headlessly first.
#include "RebuiltUnisonCore.h"
#include <cassert>
#include <memory>
#include <vector>
#include <utility>
namespace infinity::figbug_original {
namespace juce {
template<typename T> T jlimit(T lo,T hi,T v){return std::clamp(v,lo,hi);}
inline bool exactlyEqual(float a,float b){return a==b;}
template<typename T> struct MathConstants {static constexpr T pi=T(rebuild::kPi);};
struct Random {
    uint32_t state=0x75ad1f19u;
    float nextFloat(){state^=state<<13;state^=state>>17;state^=state<<5;return float(state>>8)*(1.f/16777216.f);}
    static Random& getSystemRandom(){static thread_local Random r;return r;}
};
class AudioSampleBuffer {
public:
    AudioSampleBuffer(float* l,float* r,int samples):channels{l,r},size(samples){}
    void clear(){for(auto p:channels)std::fill_n(p,size,0.f);}
    int getNumSamples() const{return size;}
    float* getWritePointer(int c){return channels[c];}
private:float* channels[2];int size;
};
template<typename T> class OwnedArray {
    std::vector<std::unique_ptr<T>> storage;
public:
    void add(T* t){storage.emplace_back(t);}
    int size()const{return int(storage.size());}
    T* operator[](int i){return storage[size_t(i)].get();}
    const T* operator[](int i)const{return storage[size_t(i)].get();}
    T* getUnchecked(int i){return storage[size_t(i)].get();}
    const T* getUnchecked(int i)const{return storage[size_t(i)].get();}
    void clear(){storage.clear();}
    struct Iterator {
        typename std::vector<std::unique_ptr<T>>::iterator it;
        T* operator*()const{return it->get();}
        Iterator& operator++(){++it;return *this;}
        bool operator!=(Iterator o)const{return it!=o.it;}
    };
    Iterator begin(){return {storage.begin()};}
    Iterator end(){return {storage.end()};}
};
}
namespace math {
template<typename T> T pow2(T v){return v*v;}
template<typename T> T pow4(T v){return pow2(pow2(v));}
template<typename T> T pow8(T v){return pow2(pow4(v));}
template<typename T> T lerp(T a,T b,float t){return a+(b-a)*t;}
template<typename T> T min(T a,T b){return std::min(a,b);}
template<typename T> T max(T a,T b){return std::max(a,b);}
template<typename T> T minVal(T a){return a;}
template<typename T> T maxVal(T a){return a;}
}
#define GIN_HAS_SIMD 0
#define jassert(x) assert(x)
#define JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(x) x(const x&)=delete; x& operator=(const x&)=delete;
// Table bridge: caller-owned mip data, no copying in the audio callback.
// The linear interpolation expression is identical to the pinned Gin source.
// The generated built-in frames are a fixture, not third-party wavetable assets.
class BandLimitedLookupTable {
public:
    BandLimitedLookupTable(const rebuild::TableBank& b,rebuild::Wave w,double sr):bank(b),wave(w),rate(sr){}
    float process(float note,float phase){
        const int level=levelForNote(note);
        return bank.get(wave,level)[std::min(int(phase*rebuild::kTableSize),rebuild::kTableSize)];
    }
    float processLinear(float note,float phase){
        const int level=levelForNote(note);
        auto table=bank.get(wave,level);
        auto pos=std::min(int(phase*rebuild::kTableSize),rebuild::kTableSize-1);
        auto frac=(phase*rebuild::kTableSize)-pos;
        return (table[pos]*(1.0f-frac))+(table[pos+1]*frac);
    }
private:
    int levelForNote(float note) const{
        // The table index depends on pitch alone. Cache once for each note
        // to avoid repeating pow() in the fixture's table adapter.
        if(note!=lastNote){lastNote=note;lastLevel=rebuild::TableBank::level(440.*std::exp2((note-69.)/12.),rate);}
        return lastLevel;
    }
    const rebuild::TableBank& bank;rebuild::Wave wave;double rate;
    mutable float lastNote=std::numeric_limits<float>::lowest();
    mutable int lastLevel=0;
};
#include "../ThirdParty/FigBug/Gin/gin_wavetable.h"
#include "../ThirdParty/FigBug/Gin/gin_voicedstereo_excerpt.h"
#include "../ThirdParty/FigBug/Gin/gin_dcblocker.h"
#include "../ThirdParty/FigBug/Gin/gin_wtoscillators.h"
inline void WTOscillator::noteOn(float p){
    phase=p>=0?p:juce::Random::getSystemRandom().nextFloat();
    tableIndex=-1;lastTableIndex=-1;
}
inline void WTOscillator::setWavetable(Wavetable* table){bllt=table;}
#undef JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR
#undef jassert
#undef GIN_HAS_SIMD
}
