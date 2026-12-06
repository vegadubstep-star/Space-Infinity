#include "../Source/ExtendedEngine.h"
#include "../Source/SampleBlend.h"
#include "../Source/AnalogueCircuit.h"
#include <iostream>
#include <stdexcept>
void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
int main(){try{
    std::array<float,2048> left{},right{};left.fill(.2f);right.fill(-.15f);
    for(float density:{1.f,12.f,60.f})for(float size:{30.f,90.f,240.f}){
        infinity::SampleCloud cloud;double lastL=0,lastR=0;
        for(int n=0;n<96000;++n){const auto x=cloud.next(left.data(),right.data(),0,2047,.25,192000,.5f,size,density,.2f,.5f,false,true);require(std::isfinite(x[0])&&std::isfinite(x[1]),"cloud non-finite");require(std::abs(x[0])<=.20001f&&std::abs(x[1])<=.15001f,"cloud density changes gain/headroom");if(n>80000){lastL+=x[0]/15999.;lastR+=x[1]/15999.;}}
        require(std::abs(lastL-.2)<1.e-5&&std::abs(lastR+.15)<1.e-5,"cloud steady stereo level");
    }
    infinity::Granulator original,quality;
    for(int n=0;n<512;++n){original.next(left.data(),0,2047,.25,48000,.5f,90,10,0,0,false,false);quality.next(left.data(),0,2047,.25,48000,.5f,90,10,0,0,false,true);}
    auto oldChanged=original,newChanged=quality;double oldStep=0,newStep=0;
    for(int n=0;n<32;++n){const auto a=original.next(left.data(),0,2047,.25,48000,.5f,90,10,0,0,false,false),b=oldChanged.next(left.data(),0,2047,.25,48000,.5f,90,60,0,0,false,false),c=quality.next(left.data(),0,2047,.25,48000,.5f,90,10,0,0,false,true),d=newChanged.next(left.data(),0,2047,.25,48000,.5f,90,60,0,0,false,true);oldStep=std::max(oldStep,std::abs(double(a[0])-b[0]));newStep=std::max(newStep,std::abs(double(c[0])-d[0]));}
    require(oldStep>.001&&newStep==0,"density change rescales already-playing quality grains");
    for(float range:{1.f,2.f}){
        auto settings=AnalogueColourSettings::voltage(0,0,0,1,192000,range);AnalogueColour colour;double in=0,out=0;
        for(int n=0;n<192000;++n){const float x=float(.1*std::sin(2*infinity::pi*30*n/192000));const float y=colour.process(x,settings,0);if(n>96000){in+=double(x)*x;out+=double(y)*y;}}
        const double ratio=std::sqrt(out/in);require(ratio>(range==1?.95:.82),"extended analogue coupling thins bass");
        std::cout<<"Lab range "<<range<<" 30 Hz retained amplitude "<<ratio<<'\n';
    }
    std::cout<<"Nine stereo cloud operating points passed; density-step artifact "<<oldStep<<" -> "<<newStep<<"; coupling bass checks passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
