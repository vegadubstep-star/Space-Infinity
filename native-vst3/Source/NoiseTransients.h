#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace infinity {
// Original synthesised attacks. Built once outside the audio callback; playback
// uses a bounded interpolated read, with no allocations or modal maths per sample.
class NoiseTransients {
public:
    static constexpr int points=16384;
    static constexpr double rate=48000.;
    static const NoiseTransients& instance(){static const NoiseTransients bank;return bank;}
    float sample(int type,double position)const noexcept {
        if(type<1||type>5||position<0||position>=points-1)return 0;
        const int i=int(position);const float f=float(position-i);const auto& table=tables[size_t(type-1)];
        return table[size_t(i)]+f*(table[size_t(i+1)]-table[size_t(i)]);
    }
private:
    std::array<std::array<float,points>,5> tables{};
    NoiseTransients(){
        constexpr double pi=3.14159265358979323846;
        const double fundamentals[]{2700,520,1100,1850,760};
        const double decays[]{.0025,.030,.014,.007,.043};
        for(int kind=0;kind<5;++kind){uint32_t random=0x94d049bbu+uint32_t(kind)*7919u;float peak=0;double mean=0;
            auto& table=tables[size_t(kind)];
            for(int i=0;i<points;++i){const double t=i/rate;random^=random<<13;random^=random>>17;random^=random<<5;
                const double white=double(random>>8)/8388607.5-1;
                const double body=std::sin(2*pi*fundamentals[kind]*t)*std::exp(-t/decays[kind])
                    +.46*std::sin(2*pi*fundamentals[kind]*2.71*t)*std::exp(-t/(decays[kind]*.61))
                    +.21*std::sin(2*pi*fundamentals[kind]*5.43*t)*std::exp(-t/(decays[kind]*.38));
                const double click=white*std::exp(-t/(kind==0?.0011:.0018));
                table[size_t(i)]=float((kind==0?.20:.75)*body+.48*click);mean+=table[size_t(i)];
            }
            mean/=points;
            for(int i=0;i<points;++i){auto& x=table[size_t(i)];x=float((x-mean)*std::min(1.,i/12.)*std::min(1.,(points-1-i)/96.));peak=std::max(peak,std::abs(x));}
            for(auto& x:table)x*=.85f/std::max(.0001f,peak);
        }
    }
};
}
