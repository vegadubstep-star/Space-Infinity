#include "NoteStageCapture0928.h"
#include <cassert>
#include <random>
int main(){
    using namespace notestudy;
    std::mt19937 rng(1784);std::uniform_real_distribution<float> u(-1,1);
    uint64_t exact=0,postExact=0,states=0;
    for(auto host:{48000,96000})for(int mode=0;mode<=4;++mode)for(bool stereo:{false,true})for(bool move:{false,true}){
        std::array<Stage,24> v{Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),
        Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),
        Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{}),Stage(State{})};
        infinity::postsoa::Bank bank;bank.prepare(host);
        infinity::SignatureCoefficients sc;sc.prepare(host);
        Capture cap;cap.block=host/375;
        for(int n=0;n<256;++n)for(int slot=0;slot<24;++slot){
            auto& d=v[slot];
            Record q{};q.slot=slot;q.mode=mode;q.flags=(stereo?Stereo:0u)|Circuit;
            float rawValue=.5f*u(rng),rawSide=.35f*u(rng);
            double voiceG=.03+.005*slot+(move?.005*std::sin(.03*n):0);
            float voiceFc=400.f+slot*60.f+(move?float(150*std::sin(.03*n)):0.f);
            float voiceOnePole=.08f,voiceRes=.3f+.1f*(move?u(rng):0.f),voiceSignature=.72f,character=.3f;
            auto secondary=infinity::SecondaryFilterSettings::prepare((slot+n/64)%4,host,800+float(slot*50),.23f);
            auto colour=AnalogueColourSettings::make(.13f,.27f,.31f,.2f,host),voltageColour=AnalogueColourSettings::voltage(.18f,.2f,.14f,.15f,host,1.6f);
            float rawSub=.03f*u(rng),bypass=.02f*u(rng),bypassSide=.04f*u(rng),foundation=.015f*u(rng);
            float drive=.22f,voltageBlend=.2f+.3f*float(slot%3),level=.17f*u(rng)+.2f,processedDrive=move?.18f*u(rng):0.f,delayedOnsetGain=float((n%64)/64.0);
            double dcCoefficient=std::exp(-6.283185307179586*3.0/host);
            float density=.66f,centreWeight=.37f;
            q.input={rawValue,rawSide,voiceG,voiceFc,voiceOnePole,voiceRes,voiceSignature,character,dcCoefficient,double(secondary.mode),
                secondary.g,secondary.k,secondary.slew,secondary.a,sc.bass,rawSub,bypass,bypassSide,foundation,drive,voltageBlend,level,processedDrive,delayedOnsetGain,level,centreWeight,density,.3f,-.2f};
            q.colour=settings(colour);q.voltageColour=settings(voltageColour);q.before=snapshot(d);
            assert(snapshot(Stage(q.before))==q.before);++states;
            float filtered,filteredSide=0;
            if(mode==0){d.cutoff+=voiceOnePole*(rawValue*(1+voiceRes*.7f)-d.cutoff);filtered=d.cutoff;}
            else{
                d.svf.prepare(voiceG,1.4142f-voiceRes*1.34f);
                if(mode==4)d.svfCascade.prepare(voiceG,1.4142f);
                if(stereo){auto response=infinity::svfStereoPair(d.svf,rawValue,rawSide,d.filterState,d.filterSideState,mode==4?0:mode-1);
                    if(mode==4)response=infinity::svfStereoPair(d.svfCascade,response[0],response[1],d.filterCascade,d.filterSideCascade,0);filtered=response[0];filteredSide=response[1];}
                else{auto response=d.svf.process(rawValue,d.filterState);filtered=mode==4?d.svfCascade.process(response[0],d.filterCascade)[0]:response[size_t(mode-1)];}
            }
            if(!stereo||mode==0){d.stereoSide+=voiceOnePole*(rawSide*(stereo?1+voiceRes*.7f:1)-d.stereoSide);filteredSide=d.stereoSide;}
            d.signature.resonanceBody(filtered,filteredSide,voiceSignature,mode,voiceRes,voiceFc,sc);
            d.secondaryFilter.process(filtered,filteredSide,secondary);
            float channels[]{filtered+filteredSide,filtered-filteredSide};
            for(size_t ch=0;ch<2;++ch){const float in=channels[ch];channels[ch]=in-d.dcInput[ch]+dcCoefficient*d.dcOutput[ch];d.dcInput[ch]=in;d.dcOutput[ch]=channels[ch];}
            filtered=.5f*(channels[0]+channels[1]);filteredSide=.5f*(channels[0]-channels[1]);
            q.output[0]=filtered;q.output[1]=filteredSide;
            if(processedDrive!=0.f){const float ratio=(1.f+9.f*std::clamp(drive+.45f*processedDrive,0.f,1.f))/(1.f+9.f*drive);filtered=std::tanh(filtered*ratio);filteredSide=std::tanh(filteredSide*ratio);}
            q.output[2]=filtered;q.output[3]=filteredSide;
            float body=filtered+rawSub+bypass;if(foundation!=0)body+=foundation;
            float voltageL=body+filteredSide+bypassSide,voltageR=body-filteredSide-bypassSide;
            q.output[4]=voltageL;q.output[5]=voltageR;
            float voiceL=voltageL*level,voiceR=voltageR*level;
            auto old=infinity::colourPair(d.colour,colour,voiceL,voiceR);voiceL=old[0];voiceR=old[1];
            auto newer=infinity::colourPair(d.voltageColour,voltageColour,voltageL,voltageR);
            voiceL+=voltageBlend*(newer[0]*level-voiceL);voiceR+=voltageBlend*(newer[1]*level-voiceR);
            voiceL*=delayedOnsetGain;voiceR*=delayedOnsetGain;
            q.output[6]=voiceL;q.output[7]=voiceR;q.after=snapshot(d);
            q.postBefore=Capture::postState(bank,slot);
            const infinity::postsoa::Controls controls(voiceSignature,density);
            infinity::postsoa::scalarOne(bank,slot,voiceL,voiceR,centreWeight,true,controls,sc);
            q.output[8]=voiceL;q.output[9]=voiceR;q.postAfter=Capture::postState(bank,slot);
            assert(replay(q));++exact;assert(cap.replayPost(q));++postExact;
        }
    }
    std::printf("synthetic actual original kernel grid: states=%llu,stage=%llu,post=%llu\n",(unsigned long long)states,(unsigned long long)exact,(unsigned long long)postExact);
}
