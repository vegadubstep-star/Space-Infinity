#include "GinWavetableCore.h"
#include <bit>
#include <cstdlib>
#include <iostream>
#include <iomanip>
#include <memory>
#include <random>
using namespace gingraft;
static float original(int wave,float phase,double freq,double rate) {
    float sum=0;
    if(wave==0){
        for(int k=1;k<tableSize/2&&freq*k<rate/2;++k){
            float fk=float(k);sum+=(k%2==0?1:-1)*std::sin(fk*(phase*2*pi))/fk;
        }
        return -2.f/pi*sum;
    }
    for(int k=1;k<tableSize/2&&freq*k<rate/2;k+=2){
        float fk=float(k);sum+=std::sin(fk*(phase*2*pi))/fk;
    }
    return 4.f/pi*sum;
}
int main(){
    uint64_t tableChecks=0,readChecks=0,layoutChecks=0;
    std::mt19937 rng(98231);
    for(int host:{44100,48000,96000}){
        auto bank=std::make_unique<TableBank>(host*4);
        for(int b=0;b<bands;++b)for(int w=0;w<2;++w){
            const auto& t=bank->data[w][b];
            const double top=440.*std::exp2((double((b+1)*notesPerTable)+.5-69.)/12.);
            if(t[tableSize]!=t[0])return 1;
            for(int i=0;i<tableSize;i+=17){
                if(t[i]!=original(w,float(i)/tableSize,top,host*4))return 2;
                ++tableChecks;
            }
            for(int i=0;i<8000;i+=8){
                alignas(32) float phase[8],actual[8];
                for(int j=0;j<8;++j)phase[j]=float(rng())/float(UINT32_MAX);
                if(i==0){phase[0]=0;phase[1]=1;phase[2]=std::nextafter(1.f,0.f);}
                _mm256_store_ps(actual,read8(t,phase));
                for(int j=0;j<8;++j){if(actual[j]!=read(t,phase[j]))return 3;++readChecks;}
            }
        }
        for(int voices=1;voices<=8;++voices)
            for(float range:{0.f,.1f,.6f,1.5f,2.f})
                for(float spread:{0.f,.2f,.8f,1.f}){
                    auto a=Detune::make(voices,range,spread);
                    for(int i=0;i<voices;++i){
                        if(voices==1){if(a.ratio[i]!=1||a.pan[i]!=0||a.gain!=1)return 4;}
                        else{
                            auto offset=-range/2+(range/(voices-1))*i;
                            const float pan=std::clamp(-spread+(spread*2/(voices-1))*i,-1.f,1.f);
                            if(a.ratio[i]!=std::exp2(double(offset)/12.)||a.pan[i]!=pan||a.gain!=float(std::sqrt(voices)))return 5;
                        }
                        ++layoutChecks;
                    }
                }
    }
    std::cout<<"exact additive table samples "<<tableChecks<<"; exact scalar/time-vector reads "<<readChecks<<"; original Gin distribution checks "<<layoutChecks<<"\n";
}
