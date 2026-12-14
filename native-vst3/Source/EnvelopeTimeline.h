#pragma once
#include <algorithm>

namespace infinity {
class EnvelopeTimeline {
public:
    double span(double duration,double minimum) noexcept {
        if(duration>seconds)
            seconds=std::max({minimum,duration*1.2,seconds*2.0});
        return std::max(minimum,seconds);
    }

    void reset() noexcept { seconds=0; }

private:
    double seconds=0;
};
}
