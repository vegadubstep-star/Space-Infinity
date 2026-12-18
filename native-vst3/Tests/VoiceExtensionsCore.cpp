#include "../Source/VoiceExtensions.h"
#include "../Source/CircuitVoicing.h"
#include "../Source/MusicalTail.h"
#include <iostream>
#include <cstdlib>
using namespace infinity;
static void require(bool ok,const char* name){if(!ok){std::cerr<<"FAIL: "<<name<<"\n";std::exit(1);}}
static double response(int mode,double sr,double hz,float cutoff){
    SecondaryFilter filter;
    const auto settings=SecondaryFilterSettings::prepare(mode,sr,cutoff,0);
    double energy=0;
    for(int i=0;i<int(sr);++i){
        float mid=float(std::sin(6.283185307179586*hz*i/sr)),side=0;
        const float dry=mid;filter.process(mid,side,settings);
        require(std::isfinite(mid)&&side==0,"finite, mono stays mono");
        if(!mode)require(mid==dry,"off is exact");
        if(i>sr/2)energy+=mid*mid;
    }
    return std::sqrt(energy/(sr/2));
}
static double circuitResponse(double hz,double sr,float density) {
    CircuitVoicing circuit;circuit.prepare(sr);double energy=0;
    for(int i=0;i<int(sr);++i){const float x=.1f*float(std::sin(6.283185307179586*hz*i/sr));
        const float y=circuit.process(x,0,.65f,density);if(i>sr/2)energy+=y*y;}
    return std::sqrt(energy/(sr/2));
}
int main(){
    for(int k=0;k<=100;++k){
        const float mix=k*.01f;const auto old=bodyMixer(mix,.7f,.4f,0),enhanced=bodyMixer(mix,.7f,.4f,1);
        require(old.a==(1-mix)*.7f&&old.b==mix*.4f,"old linear mixer parity");
        require(enhanced.a>=old.a&&enhanced.b>=old.b&&enhanced.a+enhanced.b<1.05f,"bounded complementary level");
        const auto muted=bodyMixer(mix,.7f,0,1);require(muted.a==old.a&&muted.b==0,"disabled oscillator unchanged");
    }
    const auto normal=bodyMixer(.5f,1,1,0),enhanced=bodyMixer(.5f,1,1,1);
    require(enhanced.a*enhanced.a+enhanced.b*enhanced.b>1.6f*(normal.a*normal.a+normal.b*normal.b),"reduced power hole");
    require(enhanced.a+enhanced.b<1.33f,"bounded coherent sum");

    require(filterKeyOctaves(60,1)==0&&filterKeyOctaves(72,1)==1&&filterKeyOctaves(48,.5f)==-.5f,"key tracking units");
    require(warpEnvelopeScale(3,.8f,.7f,.2f,.5f)==.6f&&warpEnvelopeScale(2,.8f,.7f,.2f,1)==.7f,"warp depth and legacy parity");
    for(double sr:{44100.,48000.,96000.}){
        const auto lowBefore=circuitResponse(300,sr,0),lowAfter=circuitResponse(300,sr,1);
        const auto highBefore=circuitResponse(3000,sr,0),highAfter=circuitResponse(3000,sr,1);
        require((lowAfter/highAfter)>(lowBefore/highBefore)*1.06,"measured low-mid body gain");
        require(circuitResponse(45,sr,1)>=circuitResponse(45,sr,0)*.98,"sub foundation not attenuated");
        const auto off=LayerEnvelopeSettings::prepare(false,sr,.1f,.2f,.4f,.4f);
        const auto on=LayerEnvelopeSettings::prepare(true,sr,.1f,.2f,.4f,.4f);
        LayerEnvelope bypass,layer;
        for(int i=0;i<int(sr*.1);++i){require(bypass.tick(off,false)==1,"disabled exact");layer.tick(on,false);}
        require(layer.level>.998f,"layer attack timing");
        for(int i=0;i<int(sr*.21);++i)layer.tick(on,false);
        require(std::abs(layer.level-.4f)<.002f,"decay and sustain");
        for(int i=0;i<int(sr*.4);++i)layer.tick(on,true);
        require(layer.level<.0005f&&layer.level>=0,"release -60 dB");
        const float prior=layer.level;require(std::abs(layer.tick(off,true)-prior)<.01f,"disable crossfade");
        for(int i=0;i<int(sr*.08);++i)layer.tick(off,true);
        require(layer.level==1,"off settles to unity");
        require(response(1,sr,50,500)<.02,"HP removes low tone");
        require(response(1,sr,2000,500)>.65,"HP retains high tone");
        require(response(2,sr,3000,400)<.03,"LP removes high tone");
        require(response(2,sr,50,400)>.69,"LP retains low tone");
        require(response(3,sr,500,500)>.45,"BP retains center");
        require(response(0,sr,500,500)>.69,"off retains tone");
        SecondaryFilter filter;float last=0;
        for(int i=0;i<int(sr*.6);++i){
            const int mode=(i/int(sr*.1))%4;
            auto settings=SecondaryFilterSettings::prepare(mode,sr,i<int(sr*.3)?100:16000,.9f);
            float mid=.15f*float(std::sin(6.283185307179586*180*i/sr)),side=mid*.3f;
            filter.process(mid,side,settings);
            require(std::isfinite(mid)&&std::isfinite(side)&&std::abs(mid-last)<.12f,"mode and cutoff automation continuous");
            last=mid;
        }
    }
    std::cout<<"PASS voice extensions: 44.1/48/96 kHz\n";
}
