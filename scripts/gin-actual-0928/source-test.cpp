#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../Source/GinNativeSource0928.h"
#include <bit>
#include <iostream>
#include <memory>
#include <cstdint>
#include <iomanip>
int main(){
    using namespace infinity::gin0928;
    uint32_t seed=0x9172ad31;
    auto random=[&](){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return double(seed)/4294967296.;};
    uint64_t samples=0,transitions=0;double maxStep=0.;
    for(int host:{44100,48000,96000}){
        auto bank=std::make_unique<Bank>(host*4.);
        for(int shape=0;shape<2;++shape){
            // Each dynamic band boundary uses identical table on both sides.
            // Check with all 2049 samples, including encoded wrap endpoint.
            for(int j=0;j<bands-1;++j){
                int h=j,k=j+1;
                const auto a=bank->read(shape,bank->threshold[j],h);
                const auto b=bank->read(shape,std::nextafter(bank->threshold[j],1.),k);
                assert(a.b==b.a);
                for(int i=0;i<=tableSize;++i){
                    double x=(*a.a)[i]+((*a.b)[i]-(*a.a)[i])*a.fraction;
                    double y=(*b.a)[i]+((*b.b)[i]-(*b.a)[i])*b.fraction;
                    maxStep=std::max(maxStep,std::abs(y-x));assert(std::abs(y-x)<2e-7);++transitions;
                }
            }
            for(int mode=0;mode<5;++mode){
                alignas(32) double a[8],b[8];
                for(int t=0;t<8;++t)a[t]=b[t]=random();
                int hint=0;
                for(int n=0;n<100000;++n){
                    const float t=float(n)/float(host*4);
                    const float spread=.7f+.65f*std::sin(2*pi*31*t);
                    const auto g=Geometry::make(8,spread,.5f+.45f*std::sin(2*pi*7*t));
                    Input in;in.count=8;in.shape=shape;in.baseRate=.016*(1+.8*std::sin(2*pi*17*t));in.localSpread=.01*std::sin(2*pi*101*t);
                    in.gain=.6f+.2f*std::sin(2*pi*3*t);in.width=.5f+.45f*std::sin(2*pi*11*t);
                    if(mode==1)in.baseRate*=.1;if(mode==2)in.baseRate*=5;if(mode==3)in.baseRate*=40;if(mode==4)in.baseRate*=-1;
                    const auto p=prepare(*bank,g.ratio.data(),in,hint);
                    float ml=.2f,sl=-.1f,mr=ml,sr=sl;
                    scalar(p,a,8,ml,sl);eight(p,b,mr,sr);
                    assert(std::bit_cast<uint32_t>(ml)==std::bit_cast<uint32_t>(mr));
                    assert(std::bit_cast<uint32_t>(sl)==std::bit_cast<uint32_t>(sr));
                    for(int i=0;i<8;++i)assert(std::bit_cast<uint64_t>(a[i])==std::bit_cast<uint64_t>(b[i]));
                    samples+=8;
                }
            }
        }
    }
    std::cout<<"exact independent tap ages "<<samples<<"; continuous band threshold checks "<<transitions<<"; max float boundary delta "<<std::setprecision(10)<<maxStep<<"\n";
}
