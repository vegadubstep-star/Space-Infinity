#pragma once
// BS.1770 weighting and relative/absolute gating reused from ReviewInstalled.cpp.
// Fixed 48 kHz; audit LUFS is reported only at this rate.
namespace soundaudit {
struct Biquad {double b0,b1,b2,a1,a2,z1=0,z2=0;double tick(double x){double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return y;}};
// ITU-R BS.1770 K weighting at the fixed 48 kHz authoring rate; stereo weights 1,1.
struct Meter {
    std::array<Biquad,2> shelf{{{1.53512485958697,-2.69169618940638,1.19839281085285,-1.69065929318241,.73248077421585},{1.53512485958697,-2.69169618940638,1.19839281085285,-1.69065929318241,.73248077421585}}};
    std::array<Biquad,2> high{{{1,-2,1,-1.99004745483398,.99007225036621},{1,-2,1,-1.99004745483398,.99007225036621}}};
    std::array<double,19200> ring{};std::vector<double> windows;double sum=0;int position=0;
    void tick(float l,float r){const double a=high[0].tick(shelf[0].tick(l)),b=high[1].tick(shelf[1].tick(r)),e=a*a+b*b;sum+=e-ring[size_t(position%19200)];ring[size_t(position%19200)]=e;++position;if(position>=19200&&(position-19200)%4800==0)windows.push_back(std::max(0.0,sum/19200));}
    static double db(double x){return -.691+10*std::log10(std::max(1.e-30,x));}
    double loudness()const{double total=0;int count=0;for(auto e:windows)if(db(e)>=-70){total+=e;++count;}if(!count)return -150;const double gate=std::max(-70.0,db(total/count)-10);total=0;count=0;for(auto e:windows)if(db(e)>=gate){total+=e;++count;}return count?db(total/count):-150;}
};
}
