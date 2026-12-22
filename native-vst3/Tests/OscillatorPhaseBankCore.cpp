#include "OscillatorPhaseBank.h"
#include <array>
#include <cstdint>
#include <iostream>
#include <random>
#include <cstring>
int main(){
    std::array<infinity::OscillatorPhaseBank,24> banks{};
    std::mt19937_64 rng(123456);
    for(auto& b:banks){
        if((reinterpret_cast<std::uintptr_t>(b.data())&31u)!=0||b.extras().data()!=b.data()+1)return 1;
        b.main()=.123;b.extras().fill(.456);
        if(b.main()!=.123||b.lanes[127]!=.456)return 2;
    }
    for(int n=0;n<1000000;++n){
        auto& b=banks[rng()%banks.size()];
        const auto lane=rng()%128;const double phase=double(rng()>>11)*0x1.0p-53;
        (lane==0?b.main():b.extras()[lane-1])=phase;
        if(b.lanes[lane]!=phase)return 3;
        const auto retained=b;
        b={};b=retained;
        if(std::memcmp(b.data(),retained.lanes.data(),sizeof(b))!=0)return 4;
    }
    std::cout<<"1M aligned phase bank copy, central/extra access and retained phase checks\n";return 0;
}
