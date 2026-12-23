#include "CompactNativeMip.h"
#include <iostream>
#include <vector>
#include <fstream>
#include <stdexcept>
#include <cassert>
using namespace infinity::compactmip;
int main(int argc,char** argv) {
    if(argc!=4)return 2;
    const int rate=std::stoi(argv[1]),freq=std::stoi(argv[2]);
    std::vector<float> bank(layout.stride);
    std::ifstream in(argv[3],std::ios::binary);
    for(int j=0;j<16;++j){
        std::array<float,512> source{};
        in.read(reinterpret_cast<char*>(source.data()),sizeof(source));
        if(!in)return 3;
        fill(bank.data()+layout.offsets[j],source.data(),layout.lengths[j]);
    }
    std::vector<float> output(rate);
    for(int i=0;i<rate;++i) {
        double phase=double(i)*freq/rate;phase-=std::floor(phase);
        output[i]=sample(bank.data(),phase,double(freq)/rate);
    }
    std::cout.write(reinterpret_cast<char*>(output.data()),output.size()*sizeof(float));
    // Check limits and continuity at every transition boundary.
    for(int j=0;j<15;++j)for(int i=0;i<1024;++i){
        double p=double(i)/1024,step=layout.ends[j];
        float a=sample(bank.data(),p,step-1.e-12),b=sample(bank.data(),p,step+1.e-12);
        if(!std::isfinite(a)||!std::isfinite(b)||std::abs(a-b)>3.e-6f)return 4;
    }
}
