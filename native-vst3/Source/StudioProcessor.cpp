#include "PluginProcessor.h"
#include "ModulationPrecision.h"
#include <complex>

namespace {
constexpr const char* presetFxEnableIds[]{"compEnabled","delayEnabled","convolverEnabled","gateEnabled","chorusEnabled","flangerEnabled","phaserEnabled","reverbEnabled","distEnabled"};
}
std::array<int,9> SpaceInfinityProcessor::presetFxOrder() const {
    std::array<int,9> result{};const auto bits=presetFxOrderBits.load();
    for(int i=0;i<9;++i)result[size_t(i)]=int((bits>>(i*4))&15);return result;
}
void SpaceInfinityProcessor::movePresetEffect(int stage,int direction){
    if(comparingOriginalPreset())compareOriginalPreset(false);
    auto order=presetFxOrder();const int present=presetFxPresence();
    for(int i=0;i<9;++i)if(order[size_t(i)]==stage){
        int next=i+(direction<0?-1:1);while(next>=0&&next<9&&!(present&(1<<order[size_t(next)])))next+=direction<0?-1:1;
        if(next<0||next>=9)return;std::swap(order[size_t(i)],order[size_t(next)]);
        uint64_t bits=0;for(int j=0;j<9;++j)bits|=uint64_t(order[size_t(j)])<<(4*j);presetFxOrderBits.store(bits);updateHostDisplay();return;
    }
}
int SpaceInfinityProcessor::presetFxPresence() const {
    int enabled=0;for(int i=0;i<9;++i)if(state.getRawParameterValue(presetFxEnableIds[i])->load()>.5f||(i==3&&state.getRawParameterValue("pumpEnabled")->load()>.5f))enabled|=1<<i;
    const int mask=presetFxMask.load();return mask<0?enabled:mask|enabled;
}
void SpaceInfinityProcessor::setPresetEffectPresent(int stage,bool present){
    if(stage<0||stage>=9)return;
    if(comparingOriginalPreset())compareOriginalPreset(false);
    const int mask=presetFxPresence();presetFxMask.store(present?mask|(1<<stage):mask&~(1<<stage));
    auto* p=state.getParameter(presetFxEnableIds[stage]);p->beginChangeGesture();p->setValueNotifyingHost(present?1.f:0.f);p->endChangeGesture();
    if(stage==3&&!present){auto* pump=state.getParameter("pumpEnabled");pump->beginChangeGesture();pump->setValueNotifyingHost(0);pump->endChangeGesture();}
    if(present)collapsePresetEffect(stage,false);updateHostDisplay();
}
void SpaceInfinityProcessor::replacePresetEffectsWithRack(){
    const auto legacy=[&](const char* id){
        if(const auto* value=state.getRawParameterValue(id))return value->load(std::memory_order_relaxed);
        jassertfalse;
        return 0.0f;
    };
    const auto present=presetFxPresence();
    if(!spaceStack||(present==0&&legacy("eqEnabled")<.5f))return;

    size_t nextPosition=0;
    bool remapped=false;
    const auto addModule=[&](int kind)->juce::String{
        const auto existing=spaceStack->order();
        spaceStack->addEffect(kind);
        const auto updated=spaceStack->order();
        if(updated.size()!=existing.size()+1)return {};
        const int slot=updated.back().first;
        spaceStack->moveEffect(slot,int(nextPosition++));
        return "SS_S"+juce::String(slot+1)+"_";
    };
    const auto setValue=[&](const juce::String& id,float value){
        if(auto* target=state.getParameter(id))
            target->setValueNotifyingHost(target->convertTo0to1(value));
    };
    const auto reroute=[&](const juce::String& oldId,const juce::String& newId){
        if(flexibleTargetIndex(newId)<0)return;
        for(int source=0;source<11;++source)for(int slot=0;slot<16;++slot){
            const auto property=flexibleTargetId(source,slot);
            if(state.state.getProperty(property).toString()!=oldId)continue;
            state.state.setProperty(property,newId,nullptr);
            remapped=true;
        }
    };
    const auto nearestIndex=[](float value,const auto& values){
        int best=0;
        for(int i=1;i<int(values.size());++i)
            if(std::abs(value-values[size_t(i)])<std::abs(value-values[size_t(best)]))best=i;
        return best;
    };
    const auto wetEQ=[&](const juce::String& root,const juce::String& module,int gainBase,int freqBase){
        const char* bandNames[]{"Low","Mid","High"};
        for(int band=0;band<3;++band){
            const auto input=root+bandNames[band];
            setValue(module+juce::String(gainBase+band),legacy((input+"Gain").toRawUTF8()));
            setValue(module+juce::String(freqBase+band),legacy((input+"Freq").toRawUTF8()));
            reroute(input+"Gain",module+juce::String(gainBase+band));
            reroute(input+"Freq",module+juce::String(freqBase+band));
        }
    };
    auto remaining=present;
    constexpr int equivalents[]{8,9,2,14,1,12,11,10,3};
    for(int stage:presetFxOrder()){
        if((present&(1<<stage))==0)continue;
        // Audio-triggered sidechain stays available on the dedicated Gate page.
        if(stage==3&&legacy("gateEnabled")<.5f&&legacy("sidechainSource")>.5f)continue;
        const auto kind=equivalents[stage];
        const auto prefix=addModule(kind);
        if(prefix.isEmpty())break;
        const auto module=prefix+"fx"+juce::String(kind)+"p";
        const auto control=[&](int index,float value){setValue(module+juce::String(index),value);};
        const auto copy=[&](int index,const char* id,float scale=1.f){
            control(index,legacy(id)*scale);
            reroute(id,module+juce::String(index));
        };
        setValue(prefix+"matchGain",0);
        const bool enabled=legacy(presetFxEnableIds[stage])>.5f||(stage==3&&legacy("pumpEnabled")>.5f);
        const auto levelId="fxOutput"+juce::String(stage);
        const auto output=legacy(levelId.toRawUTF8());
        if(stage==0)setValue(prefix+"post8",output);
        else if(stage==2)setValue(prefix+"trim",output);
        else if(stage==4)setValue(prefix+"level",output);
        else control(1,output);

        switch(stage){
            case 0:{
                control(0,enabled?0.f:1.f);
                const int mode=int(legacy("compMode"));
                const char* offsets[]{"compLowOffset","compMidOffset","compHighOffset"};
                const char* gains[]{"compLowGain","compMidGain","compHighGain"};
                const float amount=mode==0?legacy("compAmount"):1.f;
                for(int band=0;band<3;++band){
                    const int first=band==0?2:13+4*(band-1);
                    const float offset=mode==0?-30*amount-3*float(band):mode==2?legacy(offsets[band]):0.f;
                    control(first,legacy("compThreshold")+offset);
                    control(first+1,1+(legacy("compRatio")-1)*amount);
                    copy(first+2,"compAttack");copy(first+3,"compRelease");
                    control(9+band,(mode==2?legacy(gains[band]):0.f)+legacy("compGain"));
                }
                copy(6,"compMix",100);
                copy(7,"compXLow");copy(8,"compXHigh");
                setValue(prefix+"post8",output+legacy("compOutput"));
                reroute("compThreshold",module+"2");
                reroute("compRatio",module+"3");
                break;
            }
            case 1:{
                control(0,enabled?0.f:1.f);
                const bool classic=int(legacy("echoMode"))==0;
                const bool linked=classic||legacy("echoLink")>.5f;
                const bool ping=classic?legacy("delayMode")>.5f:int(legacy("echoMode"))==2;
                constexpr std::array<float,13> rackBeats{0,.125f,.25f,.375f,1.f/6,.5f,.75f,1.f/3,1,1.5f,2.f/3,2,4};
                constexpr float oldBeats[]{0,.0625f,.125f,.25f,.5f,1,2,4};
                constexpr float oldDelayBeats[]{0,.25f,.5f,.75f,1};
                for(int channel=0;channel<2;++channel){
                    const int sync=int(legacy(classic?"delaySync":(channel==0||linked?"echoSyncL":"echoSyncR")));
                    const float factor=classic?(channel==1&&!ping?.75f:1.f):legacy(channel==0||linked?"echoOffsetL":"echoOffsetR");
                    const float beats=(classic?oldDelayBeats[sync]:oldBeats[sync])*factor;
                    const float ms=(sync?float(60.0/hostBpm())*beats:legacy(classic?"delayTime":(channel==0||linked?"echoTimeL":"echoTimeR"))*factor)*1000;
                    const int division=nearestIndex(beats,rackBeats);
                    control(2+channel,ms);
                    control(4+channel,sync&&division>0&&std::abs(rackBeats[size_t(division)]-beats)<.001f?float(division):0.f);
                }
                copy(6,"delayFeedback",100);
                control(7,ping?1.f:0.f);
                if(classic)copy(9,"delayTone");
                copy(11,classic?"delay":"echoMix",100);
                reroute(classic?"delay":"echoMix",module+"11");
                wetEQ("delayWet",module,13,20);
                break;
            }
            case 2:{
                setValue(prefix+"cvOff",enabled?0.f:1.f);
                setValue(prefix+"blend",100*legacy("convolverMix"));
                setValue(prefix+"size",100*legacy("irSize"));
                setValue(prefix+"irLP",legacy("irTone"));
                setValue(prefix+"attack",legacy("irAttack"));
                setValue(prefix+"decay",juce::jlimit(0.f,100.f,25.f+legacy("irDecay")*9.375f));
                setValue(prefix+"damp",100*legacy("irDamp"));
                setValue(prefix+"predelay",legacy("irPredelay"));
                setValue(prefix+"division",legacy("irSync"));
                setValue(prefix+"irgain",legacy("irGain"));
                setValue(prefix+"minimum",legacy("irMinimumPhase"));
                setValue(prefix+"irReverse",legacy("irReverse"));
                const int ir=int(legacy("irPreset"));
                juce::MemoryBlock bytes;
                if(ir==0){
                    const juce::ScopedLock lock(impulseSourceLock);
                    bytes=impulseBytes;
                }
                if(!bytes.isEmpty()){
                    const int slot=prefix.fromFirstOccurrenceOf("SS_S",false,false).getIntValue()-1;
                    spaceStack->setPresetImpulse(slot,bytes,state.state.getProperty("impulseName","Imported IR").toString());
                    setValue(prefix+"ir",10);
                }else{
                    constexpr int choices[]{0,0,1,1,6};
                    setValue(prefix+"ir",float(choices[juce::jlimit(0,4,ir)]));
                }
                reroute("convolverMix",prefix+"blend");
                break;
            }
            case 3:{
                control(0,enabled?0.f:1.f);
                constexpr std::array<float,5> rackBars{.25f,.5f,1,2,4};
                constexpr float stepBeats[]{.0625f,.125f,.25f,.5f,1,2,4};
                constexpr float curveBars[]{1.f/64,1.f/32,1.f/16,.125f,.25f,.5f,1,2,4,8,16};
                constexpr float pumpBars[]{1.f/16,.125f,.25f,.5f,1,2,4};
                const bool gate=legacy("gateEnabled")>.5f;
                const bool curve=gate&&legacy("gateMode")>.5f;
                const int stepCount=juce::jlimit(1,16,int(legacy("gateStepCount")));
                const float bars=curve?curveBars[int(legacy("gateCurveRate"))]:gate?
                    stepBeats[int(legacy("gateRate"))]*stepCount/4:pumpBars[int(legacy("pumpRate"))];
                control(2,gate?20.f:19.f);
                control(3,float(nearestIndex(bars,rackBars)));
                copy(6,gate?"gateDepth":"pumpDepth",100);
                copy(7,curve?"gateSmooth":"gateRelease");
                control(9,100);
                if(curve){
                    const int count=juce::jlimit(2,33,int(legacy("gateCurveCount")));
                    int point=1;
                    for(int i=0;i<64;++i){
                        const float phase=float(i)/64;
                        while(point<count-1&&gateCurveParameters[0][size_t(point)]->load()<phase)++point;
                        const float x0=gateCurveParameters[0][size_t(point-1)]->load(),x1=gateCurveParameters[0][size_t(point)]->load();
                        const float y0=gateCurveParameters[1][size_t(point-1)]->load(),y1=gateCurveParameters[1][size_t(point)]->load();
                        const float ratio=juce::jlimit(0.f,1.f,(phase-x0)/juce::jmax(.00001f,x1-x0));
                        control(10+i,100*(y0+(y1-y0)*ratio));
                    }
                }else if(gate){
                    for(int i=0;i<64;++i){
                        const float step=float(i*stepCount)/64;
                        control(10+i,step-std::floor(step)<legacy("gateStepWidth")?
                            100*gateParameters[size_t(juce::jmin(stepCount-1,int(step)))]->load():0.f);
                    }
                }
                break;
            }
            case 4:{
                setValue(prefix+"bypass",enabled?0.f:1.f);
                const bool dimension=legacy("chorusEngine")>.5f;
                constexpr float rates[]{.25f,.4f,.55f,.7f};
                const int mode=juce::jlimit(0,3,int(legacy("dimensionMode")));
                setValue(prefix+"mode",dimension?float(mode+1):0.f);
                setValue(prefix+"rate",dimension?rates[mode]:legacy("chorusRate"));
                setValue(prefix+"depth",dimension?float(24+12*mode):legacy("chorusDepth")*100);
                setValue(prefix+"delay",legacy("chorusDelay"));
                setValue(prefix+"tone",dimension?100*legacy("dimensionTone"):65);
                setValue(prefix+"width",dimension?100*legacy("dimensionWidth"):100.f);
                setValue(prefix+"mix",100*legacy("chorus"));
                reroute("chorus",prefix+"mix");
                reroute("chorusRate",prefix+"rate");
                reroute("dimensionWidth",prefix+"width");
                reroute("dimensionTone",prefix+"tone");
                break;
            }
            case 5:
            case 6:{
                const bool jet=stage==5;
                control(0,enabled?0.f:1.f);
                copy(2,jet?"flangerRate":"phaserRate");
                copy(3,jet?"flangerDepth":"phaserDepth",100);
                copy(4,jet?"flangerDelay":"phaserFrequency");
                copy(5,jet?"flangerFeedback":"phaserFeedback",100);
                copy(6,jet?"flanger":"phaser",100);
                control(7,jet?legacy("flangerStereo"):92.f);
                control(9,0);
                break;
            }
            case 7:{
                control(0,enabled?0.f:1.f);
                const int space=int(legacy("reverbSpace"));
                const float size=legacy("reverbSize");
                control(2,space==1?1.f:0.f);
                control(3,space==0?5.f:space==1?13.f:24.f);
                control(4,(space==0?.25f:space==1?.65f:1.1f)+size*(space==0?1.8f:space==1?3.f:5.2f));
                copy(5,"reverbSize",100);
                control(7,2500+10500*(1-legacy("reverbDamping")));
                copy(10,"reverbWidth",100);
                copy(14,"reverb",65);
                wetEQ("reverbWet",module,15,22);
                break;
            }
            case 8:{
                control(0,enabled?0.f:1.f);
                const int shape=int(legacy("distType"));
                control(2,float(shape<=12?shape:shape==15?3:shape==18?2:0));
                copy(3,"distFilterPosition");
                copy(4,"distFrequency");
                copy(5,"distQ");
                copy(6,"distFilterMorph",100);
                control(7,juce::jlimit(0.f,100.f,legacy("distDrive")*100+legacy("distInput")*1.6f));
                copy(8,"distMix",100);
                control(9,legacy("distFollowCutoff"));
                reroute("distDrive",module+"7");
                if(shape==11||shape==12)for(int curve=0;curve<2;++curve)for(int i=0;i<33;++i){
                    const int left=i/4,right=juce::jmin(8,left+1);
                    const auto id="distShape"+juce::String(curve)+"_";
                    const float a=legacy((id+juce::String(left)).toRawUTF8()),b=legacy((id+juce::String(right)).toRawUTF8());
                    control(10+curve*33+i,a+(b-a)*float(i%4)/4);
                }
                break;
            }
        }
        setValue(presetFxEnableIds[stage],0);
        const bool keepExternalPump=stage==3&&legacy("pumpEnabled")>.5f&&legacy("sidechainSource")>.5f;
        if(stage==3&&!keepExternalPump)setValue("pumpEnabled",0);
        if(!keepExternalPump)remaining&=~(1<<stage);
    }
    if(legacy("eqEnabled")>.5f){
        const auto target=addModule(6);
        if(target.isNotEmpty()){
            setValue(target+"matchGain",0);
            const auto prefix=target+"fx6p";
            constexpr int typeMap[]{0,1,2,3,4,6,5};
            for(int band=0;band<21;++band){
                const int at=2+7*band;
                setValue(prefix+juce::String(at+5),band>=7?1.f:0.f);
                if(band>=7)continue;
                const auto& ids=eqParameters[size_t(band)];
                for(int field=0;field<3;++field)setValue(prefix+juce::String(at+field),ids[size_t(field)]->load());
                setValue(prefix+juce::String(at+3),float(typeMap[int(eqTypes[size_t(band)]->load())]));
                setValue(prefix+juce::String(at+4),eqSlopes[size_t(band)]->load());
                reroute(eqId(band,"Frequency"),prefix+juce::String(at));
                reroute(eqId(band,"Gain"),prefix+juce::String(at+1));
                reroute(eqId(band,"Q"),prefix+juce::String(at+2));
            }
            setValue("eqEnabled",0);
        }
    }
    if(nextPosition>0){
        presetFxMask.store(remaining);
        if(remapped)restoreFlexibleRoutes();
        updateHostDisplay(juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
    }
}
void SpaceInfinityProcessor::collapsePresetEffect(int stage,bool collapsed){
    if(stage<0||stage>=9)return;const int mask=1<<stage;if(collapsed)presetFxCollapsed.fetch_or(mask);else presetFxCollapsed.fetch_and(~mask);updateHostDisplay();
}
void SpaceInfinityProcessor::restorePresetFxLayout(const juce::XmlElement& xml){
    uint64_t bits=0;int seen=0;const auto list=juce::StringArray::fromTokens(xml.getStringAttribute("presetFxOrder"),",","");
    if(list.size()==9)for(int i=0;i<9;++i){const auto text=list[i].trim();const int n=text.getIntValue();if(text!=juce::String(n)||n<0||n>8||(seen&(1<<n))){seen=0;break;}seen|=1<<n;bits|=uint64_t(n)<<(4*i);}
    presetFxOrderBits.store(seen==511?bits:defaultFxOrderBits);presetFxMask.store(juce::jlimit(-1,511,xml.getIntAttribute("presetFxPresence",-1)));presetFxCollapsed.store(xml.getIntAttribute("presetFxCollapsed",0)&511);
}
std::array<std::array<float,512>,2> SpaceInfinityProcessor::effectStereoScope(int stage) const {
    std::array<std::array<float,512>,2> result{};if(stage<0||stage>=9)return result;const auto s=size_t(stage);const unsigned end=effectScopeHead[s].load(std::memory_order_acquire);
    for(int ch=0;ch<2;++ch)for(unsigned i=0;i<512;++i)result[size_t(ch)][i]=effectScopeRing[s][size_t(ch)][(end+i)&511].load(std::memory_order_relaxed);return result;
}

namespace {
constexpr const char* impulseIds[]{"irPreset","irSize","irTone","irPredelay","irSync","irAttack","irDecay","irDamp","irGain","irReverse","irMinimumPhase"};
}
class ImpulseWorker final : public juce::Thread,private juce::AudioProcessorValueTreeState::Listener {
public:
    explicit ImpulseWorker(SpaceInfinityProcessor& p):Thread("Infinity IR preparation"),owner(p){
        for(const auto* id:impulseIds)owner.state.addParameterListener(id,this);startThread();
    }
    ~ImpulseWorker() override {for(const auto* id:impulseIds)owner.state.removeParameterListener(id,this);signalThreadShouldExit();stopThread(-1);}
private:
    SpaceInfinityProcessor& owner;
    void parameterChanged(const juce::String&,float) override {owner.impulseRequest.fetch_add(1,std::memory_order_relaxed);}
    void run() override {while(!threadShouldExit()){
        if(owner.impulseRequest.load(std::memory_order_relaxed)!=owner.impulseCompleted.load(std::memory_order_relaxed))owner.rebuildImpulse();
        wait(20);
    }}
};
void SpaceInfinityProcessor::startImpulseWorker(){impulseWorker=std::make_unique<ImpulseWorker>(*this);}
SpaceInfinityProcessor::~SpaceInfinityProcessor(){if(spaceStack)spaceStack->onStructureChange={};spaceStack.reset();impulseWorker.reset();}
double SpaceInfinityProcessor::getTailLengthSeconds()const{
    double tail=param("padEnvelopeRange")>.5f?std::max(1.0,double(param("release")*envelopeTimeScale(true))):1.;
    if(param("delayEnabled")>.5f){
        const bool modern=param("echoMode")>.5f;const float wet=modern?param("echoMix"):param("delay");
        if(wet>.001f){static constexpr double divisions[]{0,.0625,.125,.25,.5,1,2,4};
            const double seconds=modern?juce::jmax(param("echoTimeL")*param("echoOffsetL"),param("echoTimeR")*param("echoOffsetR")):param("delayTime");
            const int left=modern?int(param("echoSyncL")):0,right=modern?int(param("echoSyncR")):0;
            const double synced=juce::jmax(seconds,60.0/hostBpm()*divisions[juce::jmax(left,right)]*2);
            tail+=juce::jmin(modern?4.0:2.0,synced)*juce::jmax(1.0,std::log(.001)/std::log(juce::jlimit(.0001,.95,double(param("delayFeedback")))));
        }
    }
    if(param("reverbEnabled")>.5f&&param("reverb")>.001f)tail+=2+6*param("reverbSize");
    if(param("convolverEnabled")>.5f&&param("convolverMix")>.001f){static constexpr double lengths[]{4,.45,1.4,2.5,.75};
        tail+=lengths[juce::jlimit(0,4,int(param("irPreset")))]*param("irSize")+2;}
    return juce::jmin(600.0,tail)+(suiteProcessing()?spaceStack->tail():0.0);
}

void SpaceInfinityProcessor::rebuildImpulse(){
    // Serialise preparation jobs, never the audio callback. FFTs, decoding,
    // allocation and transformations all happen on the caller/worker thread.
    const juce::ScopedLock job(impulsePreparationLock);
    const unsigned request=impulseRequest.load(std::memory_order_relaxed);
    if(request==impulseCompleted.load(std::memory_order_relaxed))return;
    irBusy.store(true,std::memory_order_relaxed);
    juce::MemoryBlock bytes;{const juce::ScopedLock lock(impulseSourceLock);bytes=impulseBytes;}
    juce::AudioBuffer<float> source;double rate=48000;
    const int preset=int(param("irPreset"));
    if(preset==0&&bytes.getSize()){
        juce::WavAudioFormat format;std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(new juce::MemoryInputStream(bytes,false),true));
        if(reader){rate=reader->sampleRate;source.setSize(int(reader->numChannels),int(reader->lengthInSamples));reader->read(&source,0,source.getNumSamples(),0,true,true);}
    }else if(preset>0){
        const float duration=preset==1?.45f:preset==2?1.4f:preset==3?2.5f:.75f;
        source.setSize(2,int(rate*duration));source.clear();juce::Random random(7201+preset*97);
        for(int ch=0;ch<2;++ch)for(int i=0;i<source.getNumSamples();++i){const float t=float(i/rate),tail=std::exp(-7*t/duration);
            const float noise=random.nextFloat()*2-1;const float metal=std::sin(float(i)*.072f)+.5f*std::sin(float(i)*.1197f);
            float v=(preset==4?metal*.15f:noise*.2f)*tail;
            if(preset==1&&i%int(rate*.017+ch*43)<3)v+=.5f*tail;
            source.setSample(ch,i,v);}
        for(int ch=0;ch<2;++ch)source.addSample(ch,0,.7f);
    }
    if(source.getNumSamples()==0){source.setSize(1,1);source.setSample(0,0,1);}
    const int length=juce::jmax(1,int(double(source.getNumSamples())*param("irSize")));
    const int sync=int(param("irSync"));static constexpr double divisions[]{0,.0625,.125,.25,.5,1};
    const double preSeconds=sync?60.0/hostBpm()*divisions[sync]:param("irPredelay")*.001;
    const int pre=int(juce::jlimit(0.0,2.0,preSeconds)*rate);
    juce::AudioBuffer<float> prepared(source.getNumChannels(),length);
    const bool reverse=param("irReverse")>.5f;const float attack=param("irAttack")*.001f,decay=param("irDecay"),damp=param("irDamp"),tone=param("irTone");
    const float coeff=float(1-std::exp(-juce::MathConstants<double>::twoPi*juce::jmin(double(tone),rate*.45)/rate));
    for(int ch=0;ch<prepared.getNumChannels();++ch){float lp=0;
        for(int i=0;i<length;++i){double at=double(i)*source.getNumSamples()/length;if(reverse)at=source.getNumSamples()-1-at;
            at=juce::jlimit(0.0,double(source.getNumSamples()-1),at);const int a=int(at),b=juce::jmin(a+1,source.getNumSamples()-1);
            float v=source.getSample(ch,a)+float(at-a)*(source.getSample(ch,b)-source.getSample(ch,a));
            lp+=coeff*(v-lp);if(tone<19999)v=lp;
            const float t=float(i/rate),fade=attack>0?juce::jlimit(0.0f,1.0f,t/attack):1;
            const float envelope=fade*(decay<7.999f?std::exp(-6.9078f*t/decay):1);
            const float highLoss=std::exp(-t*damp*12);v=lp+(v-lp)*highLoss;
            prepared.setSample(ch,i,v*envelope);
        }
    }
    if(param("irMinimumPhase")>.5f)studio::minimumPhase(prepared);
    const float peak=prepared.getMagnitude(0,prepared.getNumSamples());
    prepared.applyGain(juce::Decibels::decibelsToGain(param("irGain"))/(juce::jmax(1.0f,peak)));
    juce::AudioBuffer<float> delayed(prepared.getNumChannels(),length+pre);delayed.clear();
    for(int ch=0;ch<prepared.getNumChannels();++ch)delayed.copyFrom(ch,pre,prepared,ch,0,length);
    if(request==impulseRequest.load(std::memory_order_relaxed)){
        displayedImpulseSeconds.store(float(delayed.getNumSamples()/rate));
        for(int bin=0;bin<512;++bin){const int begin=bin*delayed.getNumSamples()/512,end=juce::jmax(begin+1,(bin+1)*delayed.getNumSamples()/512);float high=0;
            for(int ch=0;ch<delayed.getNumChannels();++ch)for(int i=begin;i<juce::jmin(end,delayed.getNumSamples());++i)high=juce::jmax(high,std::abs(delayed.getSample(ch,i)));
            displayedImpulse[size_t(bin)].store(high,std::memory_order_relaxed);}
        // Serialised by impulsePreparationLock above. Reclaim superseded
        // buffers on this non-audio producer, never inside the realtime rack.
        impulseMailbox.publish(PreparedImpulse{std::move(delayed),rate});
        impulseCompleted.store(request,std::memory_order_release);
    }
    irBusy.store(false,std::memory_order_relaxed);
}

bool SpaceInfinityProcessor::sampleView(int source,SampleView& view,double from,double to){
    if(source==0){view={};return true;}
    std::shared_ptr<const WaveformOverview> overview;
    {const juce::SpinLock::ScopedTryLockType lock(sampleLock);if(!lock.isLocked())return false;const auto& sample=sampleForSource(source);view=sample.view;overview=sample.overview;}
    from=juce::jlimit(0.,1.,from);to=juce::jlimit(from,1.,to);
    if(from==0&&to==1)return true;
    if(!overview)return true;
    const int first=juce::jlimit(0,8191,int(from*8192)),last=juce::jlimit(first+1,8192,int(std::ceil(to*8192)));
    for(int bin=0;bin<512;++bin){const int begin=first+bin*(last-first)/512,end=juce::jmin(last,juce::jmax(begin+1,first+(bin+1)*(last-first)/512));float lo=0,hi=0;for(int i=begin;i<end;++i){lo=juce::jmin(lo,overview->low[size_t(i)]);hi=juce::jmax(hi,overview->high[size_t(i)]);}view.low[size_t(bin)]=lo;view.high[size_t(bin)]=hi;}
    return true;
}
float SpaceInfinityProcessor::nearestSampleZero(int source,float position,double searchMs){
    if(source==0)return position;
    std::shared_ptr<const juce::AudioBuffer<float>> audio;
    double rate=0;
    {
        const juce::SpinLock::ScopedTryLockType lock(sampleLock);
        if(!lock.isLocked())return position;
        const auto& sample=sampleForSource(source);audio=sample.audio;rate=sample.sampleRate;
    }
    const int count=audio->getNumSamples();if(count<3)return position;
    const int centre=juce::jlimit(1,count-2,juce::roundToInt(position*(count-1))),radius=juce::jmax(1,int(rate*juce::jlimit(.1,20.,searchMs)*.001));int best=centre;double cost=1.e20;
    int reference=0;
    for(int ch=1;ch<audio->getNumChannels();++ch)if(std::abs(audio->getSample(ch,centre))>std::abs(audio->getSample(reference,centre)))reference=ch;
    for(int i=juce::jmax(1,centre-radius);i<=juce::jmin(count-2,centre+radius);++i){const float before=audio->getSample(reference,i-1),after=audio->getSample(reference,i);float peak=0;for(int ch=0;ch<audio->getNumChannels();++ch)peak=juce::jmax(peak,std::abs(audio->getSample(ch,i)));if(before*after<=0){const double score=std::abs(i-centre)+peak*.25; if(score<cost){cost=score;best=i;}}}
    return cost<1.e20?float(best)/float(count-1):position;
}
std::array<float,2> SpaceInfinityProcessor::outputScopeLevels()const{
    const unsigned end=scopeWrite.load(std::memory_order_acquire),span=juce::jlimit(32u,32768u,unsigned((getSampleRate()>0?getSampleRate():48000)*state.getRawParameterValue("scopeWindow")->load()));float peak=0;double energy=0;
    for(unsigned i=0;i<span;++i){const auto pair=scopeStereo.read(end-span+i);const auto l=pair[0],r=pair[1];peak=juce::jmax(peak,juce::jmax(std::abs(l),std::abs(r)));energy+=(l*l+r*r)*.5f;}return {peak,float(std::sqrt(energy/span))};
}
std::array<float,1024> SpaceInfinityProcessor::outputScope(bool fullRate,int channel)const{
    std::array<float,1024> result{};const unsigned end=scopeWrite.load(std::memory_order_acquire);
    const float hostRate=float(getSampleRate()>0?getSampleRate():48000);
    const unsigned span=fullRate?1024u:juce::jlimit(32u,32768u,unsigned(hostRate*state.getRawParameterValue("scopeWindow")->load()));
    for(unsigned i=0;i<1024;++i){const auto pair=scopeStereo.read(end-span+i*span/1024);result[i]=channel==0?pair[0]:channel==1?pair[1]:(pair[0]+pair[1])*.5f;}
    return result;
}
std::array<float,3> SpaceInfinityProcessor::compressorLevels()const{std::array<float,3> v{};for(size_t i=0;i<3;++i)v[i]=compLevels[i].load();return v;}
std::array<float,3> SpaceInfinityProcessor::compressorReduction()const{std::array<float,3> v{};for(size_t i=0;i<3;++i)v[i]=compReduction[i].load();return v;}
std::array<float,512> SpaceInfinityProcessor::impulseView()const{std::array<float,512> v{};for(size_t i=0;i<512;++i)v[i]=displayedImpulse[i].load();return v;}
juce::String SpaceInfinityProcessor::impulseName()const{
    static constexpr const char* names[]{"CUSTOM / IMPORTED","SMALL ROOM","BRIGHT PLATE","LARGE HALL","METAL CHAMBER"};
    const int preset=int(state.getRawParameterValue("irPreset")->load());return preset==0?state.state.getProperty("impulseName","DROP OR LOAD AN IMPULSE").toString():names[juce::jlimit(0,4,preset)];
}
void SpaceInfinityProcessor::loadGatePreset(int index){
    if(index<0||index>=int(studio::gateNames.size()))return;
    const auto set=[this](const juce::String& id,float value){auto* a=state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(value));a->endChangeGesture();};
    for(auto id:{"gateEnabled","gateSync"})set(id,1);for(auto id:{"pumpEnabled","gateFilterOn","gateCutDepth","gateResDepth","gatePanDepth","gateVelPWM","gatePitchRate","gateMidiShapes","gateDelay","gateFade","gateSwing","gatePhase","gateNoteGate"})set(id,0);
    set("gateVolSource",float(gateEditorShape()));set("gateDepth",1);set("gateStepWidth",1);set("gateStepCount",16);set("gateAttack",1);set("gateRelease",3);set("gateSmooth",2);set("gatePWM",.5f);
    if(index==28){set("gateSplit",0);set("gateRetrigger",0);for(int i=0;i<16;++i)set("gateStep"+juce::String(i),studio::classicTranceGate[size_t(i)]);set("gateRate",2);useGateCurveFromSteps();}
    else if(index<20){for(int i=0;i<16;++i)set("gateStep"+juce::String(i),studio::gatePatterns[size_t(index)][size_t(i)]);set("gateRate",float(studio::gatePresetRates[size_t(index)]));useGateCurveFromSteps();
        if(index==10){set("gateCurveCount",25);set("gateCurveRate",6);for(int i=0;i<25;++i){set("gateCurveX"+juce::String(i),float(i)/24);set("gateCurveY"+juce::String(i),i%2?1:0);set("gateCurveBend"+juce::String(i),0);}}
        if(index==14){set("gateCurveCount",4);set("gateCurveRate",4);const float x[]{0,.12f,.4f,1},y[]{0,0,.55f,1};for(int i=0;i<4;++i){set("gateCurveX"+juce::String(i),x[i]);set("gateCurveY"+juce::String(i),y[i]);set("gateCurveBend"+juce::String(i),i==1?.25f:0);}}
    }else{
        const int n=index-20;const float delay[]{.08f,.03f,.24f,.015f,.12f,.15f,.07f,.15f},finish[]{.62f,.30f,.78f,.22f,.66f,.72f,.72f,.58f},floor[]{0,0,0,0,.05f,0,.35f,0};
        set("gateCurveCount",4);set("gateCurveRate",n==5?5:n==4?5:4);const float x[]{0,delay[n],finish[n],1},y[]{floor[n],floor[n],n==0?.85f:1.0f,1};for(int i=0;i<4;++i){set("gateCurveX"+juce::String(i),x[i]);set("gateCurveY"+juce::String(i),y[i]);set("gateCurveBend"+juce::String(i),i==1?(n==2?.3f:n==1?-.25f:.05f):i==2?-.25f:0);}
        if(n==7){set("gateSplit",1);set("gateLow",160);}set("gateSmooth",n==6?5:2);
    }
    set("gateMode",1);state.state.setProperty("gatePresetName",studio::gateNames[size_t(index)],nullptr);
}

void SpaceInfinityProcessor::useGateCurveFromSteps(){
    const auto set=[this](const juce::String& id,float value){auto* a=state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(value));a->endChangeGesture();};
    int count=0;float previous=state.getRawParameterValue("gateStep0")->load();
    const auto point=[&](float x,float y){set("gateCurveX"+juce::String(count),x);set("gateCurveY"+juce::String(count),y);set("gateCurveBend"+juce::String(count),0);++count;};
    point(0,previous);for(int i=1;i<16;++i){const float next=state.getRawParameterValue("gateStep"+juce::String(i))->load();if(std::abs(next-previous)>.000001f){point(float(i)/16-.00001f,previous);point(float(i)/16,next);}previous=next;}point(1,previous);
    set("gateCurveCount",float(count));set("gateCurveRate",state.getRawParameterValue("gateRate")->load()+4);set("gateMode",1);
}

void SpaceInfinityProcessor::initialiseWorkflow(){
    // Cache dynamic parameter identifiers off the audio thread.
    for(size_t i=0;i<freeMacroParameters.size();++i)freeMacroParameters[i]=state.getRawParameterValue("freeMacro"+juce::String(int(i)));
    const char* arpPrefixes[]{"stepPitch","stepOn","stepVelocity"};
    for(size_t i=0;i<arpStepParameters.size();++i)for(size_t f=0;f<3;++f)
        arpStepParameters[i][f]=state.getRawParameterValue(juce::String(arpPrefixes[f])+juce::String(int(i)));
    const char* prefixes[]{"delayWet","reverbWet"};
    const char* bands[]{"Low","Mid","High"};
    const char* fields[]{"Freq","Gain","Q"};
    for(size_t effect=0;effect<wetEQParameters.size();++effect)
        for(size_t band=0;band<3;++band)
            for(size_t field=0;field<3;++field)
                wetEQParameters[effect][band*3+field]=state.getRawParameterValue(
                    juce::String(prefixes[effect])+bands[band]+fields[field]);
    for(size_t index=0;index<fxOutputParameters.size();++index)
        fxOutputParameters[index]=state.getRawParameterValue("fxOutput"+juce::String(int(index)));
    const auto neutral=[this](const char* id,float value){if(auto* raw=state.getRawParameterValue(id))originalSampleOverrides.emplace(raw,value);};
    for(auto* id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","gateEnabled","pumpEnabled","eqEnabled","convolverEnabled","distEnabled","analogueLabEnabled","levelMatch","sampleOscEnabled","sampleCloudMix","sampleSmear","sampleDarken","sampleReverse","ampLong","ampHold","ampVelocity","lowWeight","filterEnvAmount","filterInputDrive","drive","noiseLevel","subLevel","bodyDensity","filterKeyTrack","filter2Mode","osc1LayerEnv","osc2LayerEnv","osc1DriftCents","osc2DriftCents","osc1WarpLayer","osc2WarpLayer","analogueCharacter","soundLife","presetTrim","sampleGain","presetReferenceGain","osc1Pan","samplePan","pitchEnvAmount","motionDepth","lfodepth","sampleStart","routeA","routeB","routeSub","routeNoise","designerLfoEnabled","designerLfo2Enabled","designerLfo3Enabled"})neutral(id,0);
    for(auto* id:{"sampleFidelity","sampleStereo","sampleEnd","ampTimed","ampSustain","gain","engineMode","outputSafety"})neutral(id,1);
    neutral("attack",.001f);neutral("release",.01f);

    for(int f=0;f<3;++f)for(int i=0;i<33;++i)gateCurveParameters[size_t(f)][size_t(i)]=state.getRawParameterValue("gateCurve"+juce::String(f==0?"X":f==1?"Y":"Bend")+juce::String(i));
    for(int source=0;source<11;++source)for(int slot=0;slot<16;++slot)flexibleDepth[size_t(flexibleRouteIndex(source,slot))]=state.getRawParameterValue(flexibleDepthId(source,slot));
    for(int source:{3,4,5,9})for(int slot=0;slot<16;++slot)flexiblePolarity[size_t(flexibleRouteIndex(source,slot))]=state.getRawParameterValue(modulationPolarityId(source,slot));
    for(auto& r:flexibleRoute)r.store(-1);for(auto& p:fxPeak)p.store(0);for(auto& p:fxClip)p.store(false);
    for(auto* parameter:getParameters())if(auto* ranged=dynamic_cast<juce::RangedAudioParameter*>(parameter)){
        const auto id=ranged->paramID;if(id.startsWith("filter2")||id=="bodyDensity"||id=="filterKeyTrack"||(id.startsWith("osc1")||id.startsWith("osc2"))&&(id.contains("Layer")||id.endsWith("DriftCents")||id.endsWith("WarpEnvDepth")))continue;if(id.startsWith("SS_")||id=="sampleSemitone"||id=="grainSemitone"||id=="noisePitch"||id.startsWith("lfoBendRange"))continue;if(juce::StringArray{"irSize","irTone","irAttack","irDecay","irDamp","irGain","irPredelay"}.contains(id))continue;if((id.startsWith("designerLfo")&&(id.contains("Curve")||id.contains("Bend")||id.contains("X")||id.contains("Y")))||id.startsWith("ampFlex")||id.startsWith("performanceFlex")||id.startsWith("lfoFlex")||id.startsWith("freeMacro")||id.contains("Point")||id.startsWith("gateCurve")||id.startsWith("macro")||id.startsWith("modRoute")||id.startsWith("modDepth"))continue;
        if(!id.startsWith("stepPitch")&&!id.startsWith("stepVelocity")&&id!="arpOctaves"&&id!="sequenceLength"&&id!="patternGate"&&(dynamic_cast<juce::AudioParameterFloat*>(ranged)||dynamic_cast<juce::AudioParameterInt*>(ranged)))flexibleTargetList.push_back({id,ranged->getName(80),ranged,state.getRawParameterValue(id)});
    }
    for(auto* parameter:getParameters())if(auto* ranged=dynamic_cast<juce::RangedAudioParameter*>(parameter))if(ranged->paramID.startsWith("SS_"))if(auto* offset=spaceStack->modulationOffset(ranged->paramID))flexibleTargetList.push_back({ranged->paramID,ranged->getName(100),ranged,state.getRawParameterValue(ranged->paramID),offset});
    // Keep all released modulation target indices stable as new controls appear.
    for(auto* id:{"sampleSemitone","grainSemitone","noisePitch","filterKeyTrack","filter2Cutoff","filter2Res","osc1LayerAttack","osc1LayerDecay","osc1LayerSustain","osc1LayerRelease","osc1DriftCents","osc1WarpEnvDepth","osc2LayerAttack","osc2LayerDecay","osc2LayerSustain","osc2LayerRelease","osc2DriftCents","osc2WarpEnvDepth","bodyDensity"})if(auto* ranged=state.getParameter(id))flexibleTargetList.push_back({id,ranged->getName(80),ranged,state.getRawParameterValue(id)});
    for(const auto& target:flexibleTargetList)if(!flexibleHeads.count(target.raw))flexibleHeads.emplace(target.raw,std::make_unique<std::atomic<int>>(-1));
    for(auto& next:flexibleNext)next.store(-1,std::memory_order_relaxed);
}
juce::StringArray SpaceInfinityProcessor::flexibleTargets()const{juce::StringArray result;for(const auto& t:flexibleTargetList)result.add(t.name);return result;}
void SpaceInfinityProcessor::assignFlexibleMacro(int macro,int slot,int target){assignFlexibleSource(macro==3?10:macro,slot,target);}
void SpaceInfinityProcessor::assignFlexibleSource(int source,int slot,int target){if(source<0||source>=11||slot<0||slot>=16)return;target=target>=0&&target<int(flexibleTargetList.size())?target:-1;if(target>=0&&flexibleTargetList[size_t(target)].id=="osc2WTPos"){auto* independent=state.getParameter("independentWTPos");independent->beginChangeGesture();independent->setValueNotifyingHost(1);independent->endChangeGesture();}if(source>=3&&source<=5&&target>=0&&target!=flexibleSourceTarget(source,slot)){auto* depth=state.getParameter(flexibleDepthId(source,slot));depth->beginChangeGesture();depth->setValueNotifyingHost(depth->convertTo0to1(modulationui::startingDepth(*flexibleTargetList[size_t(target)].parameter)));depth->endChangeGesture();}state.state.setProperty(flexibleTargetId(source,slot),target<0?juce::String{}:flexibleTargetList[size_t(target)].id,nullptr);flexibleRoute[size_t(flexibleRouteIndex(source,slot))].store(target);flexibleAssigned.store(std::any_of(flexibleRoute.begin(),flexibleRoute.end(),[](const auto& r){return r.load()>=0;}),std::memory_order_relaxed);}
void SpaceInfinityProcessor::restoreFlexibleRoutes(){flexibleActive.store(false,std::memory_order_relaxed);for(auto& value:flexibleValue){value.offset.store(0);value.target.store(-1);}for(int m=0;m<11;++m)for(int slot=0;slot<16;++slot){const auto id=state.state.getProperty(flexibleTargetId(m,slot)).toString();flexibleRoute[size_t(flexibleRouteIndex(m,slot))].store(flexibleTargetIndex(id));}flexibleAssigned.store(std::any_of(flexibleRoute.begin(),flexibleRoute.end(),[](const auto& r){return r.load()>=0;}),std::memory_order_relaxed);}
void SpaceInfinityProcessor::clearFlexibleRoutes(){flexibleActive.store(false,std::memory_order_relaxed);for(auto& value:flexibleValue){value.offset.store(0);value.target.store(-1);}for(int m=0;m<11;++m)for(int slot=0;slot<16;++slot)assignFlexibleSource(m,slot,-1);}
void SpaceInfinityProcessor::updateFlexibleRoutes(){
    // Nothing is routed, and no old offset/head needs clearing. Avoid reading
    // 160 unused modulation depths and rebuilding the empty routing graph.
    if(!flexibleAssigned.load(std::memory_order_relaxed)&&changedFlexibleCount==0&&changedSuiteCount==0){
        flexibleActive.store(false,std::memory_order_relaxed);
        return;
    }
    for(int i=0;i<changedSuiteCount;++i)changedSuiteOffsets[size_t(i)]->store(0,std::memory_order_relaxed);changedSuiteCount=0;bool active=false;for(int m=0;m<11;++m){const bool sourceEnabled=!sampleOriginal.load(std::memory_order_relaxed)&&(m<3||m>=6||designerEnabled[size_t(m-3)]->load()>.5f);float value=0;if(m<3||m==10)value=freeMacroParameters[size_t(m==10?3:m)]->load();else if(m==9){for(const auto& voice:voices)if(voice.active)value=juce::jmax(value,voice.env);}else if(m>=6)value=macroValues[size_t(m-6)]->load();else if(designerEnabled[size_t(m-3)]->load()>.5f)value=designerAge[size_t(m-3)]>0?designerMemory[size_t(m-3)]:lfoCurveValue(m-3,designerPhase[size_t(m-3)]);
    for(int slot=0;slot<16;++slot){const int index=flexibleRouteIndex(m,slot);auto& v=flexibleValue[size_t(index)];const auto* polarity=flexiblePolarity[size_t(index)];v.offset.store(sourceEnabled?(polarity&&polarity->load()>.5f?value*2-1:value)*flexibleDepth[size_t(index)]->load():0.f,std::memory_order_relaxed);v.target.store(flexibleRoute[size_t(index)].load(),std::memory_order_relaxed);const int target=v.target.load(std::memory_order_relaxed);active|=target>=0&&v.offset.load(std::memory_order_relaxed)!=0;if(target>=0)if(auto* offset=flexibleTargetList[size_t(target)].suiteOffset){if(std::find(changedSuiteOffsets.begin(),changedSuiteOffsets.begin()+changedSuiteCount,offset)==changedSuiteOffsets.begin()+changedSuiteCount)changedSuiteOffsets[size_t(changedSuiteCount++)]=offset;offset->store(offset->load(std::memory_order_relaxed)+v.offset.load(std::memory_order_relaxed),std::memory_order_relaxed);} }}
    for(int i=0;i<changedFlexibleCount;++i)changedFlexibleHeads[size_t(i)]->store(-1,std::memory_order_relaxed);changedFlexibleCount=0;
    for(int i=175;i>=0;--i){const int target=flexibleValue[size_t(i)].target.load(std::memory_order_relaxed);if(target<0){flexibleNext[size_t(i)].store(-1,std::memory_order_relaxed);continue;}
        auto* head=flexibleHeads.find(flexibleTargetList[size_t(target)].raw)->second.get();const int next=head->load(std::memory_order_relaxed);flexibleNext[size_t(i)].store(next,std::memory_order_relaxed);head->store(i,std::memory_order_relaxed);
        if(next<0)changedFlexibleHeads[size_t(changedFlexibleCount++)]=head;
    }
    flexibleActive.store(active,std::memory_order_relaxed);
}
namespace {
int performanceTarget(const juce::String& id){static const char* ids[]{"","cutoff","detune","reverb","attack","drive","delay","chorus","mix","release","res","noiseLevel","osc1Width","osc2Width","gain","ampDecay","ampSustain","motionDepth","motionSpeed","lfodepth","analogueCharacter","designerLfo2Speed","designerLfo3Speed","wavetableScan","gateDepth","pitchBend","osc1WarpAmount","osc2WarpAmount"};for(int i=1;i<28;++i)if(id==ids[i])return i;return -1;}
}
int SpaceInfinityProcessor::legacyTargetIndex(const juce::String& id){return performanceTarget(id);}
bool SpaceInfinityProcessor::dropModulation(const juce::String& description,const juce::String& parameter){
    const bool amp=description=="INFINITY:ENV:0",performance=description.startsWith("INFINITY:PERFORMANCE:"),lfo=description.startsWith("INFINITY:LFO:"),macro=description.startsWith("INFINITY:MACRO:");if(!amp&&!performance&&!lfo&&!macro)return false;
    const int n=description.fromLastOccurrenceOf(":",false,false).getIntValue();if(n<0||n>(macro?3:2))return false;
    const int target=flexibleTargetIndex(parameter);if(target<0)return false;
    const auto activate=[&]{if(parameter=="labWarmth"||parameter=="labMovement"||parameter=="labVariation"){state.getParameter("engineMode")->setValueNotifyingHost(0);state.getParameter("analogueLabEnabled")->setValueNotifyingHost(1);auto* range=state.getParameter("analogueLabRange");if(param("analogueLabRange")<1)range->setValueNotifyingHost(range->convertTo0to1(1));}if(parameter=="subLevel")state.getParameter("subEnabled")->setValueNotifyingHost(1);if(lfo)state.getParameter(lfoParameterId(n,"Enabled"))->setValueNotifyingHost(1);};
    if(modulationDepthFor(description,parameter).isNotEmpty()){activate();return true;}
    // Existing voice-local envelope routes retain polyphonic cutoff/pitch etc.
    const int old=performanceTarget(parameter);
    if(amp&&old>0&&old!=17&&old!=19){for(int slot=0;slot<3;++slot)if(state.getRawParameterValue(modulationRouteId(7,slot,false))->load()<.5f){auto* route=state.getParameter(modulationRouteId(7,slot,false));route->beginChangeGesture();route->setValueNotifyingHost(route->convertTo0to1(float(old)));route->endChangeGesture();auto* depth=state.getParameter(modulationRouteId(7,slot,true));depth->setValueNotifyingHost(depth->convertTo0to1(.25f));auto* polarity=state.getParameter(modulationPolarityId(7,slot,true));polarity->setValueNotifyingHost(polarity->convertTo0to1(1));activate();return true;}}
    const int source=amp?9:macro&&n==3?10:n+(performance?6:lfo?3:0);for(int slot=0;slot<16;++slot)if(flexibleSourceTarget(source,slot)<0){assignFlexibleSource(source,slot,target);const auto depthId=flexibleDepthId(source,slot);auto* initialDepth=state.getParameter(depthId);initialDepth->beginChangeGesture();initialDepth->setValueNotifyingHost(initialDepth->convertTo0to1(lfo?modulationui::startingDepth(*flexibleTargetList[size_t(target)].parameter):.25f));initialDepth->endChangeGesture();state.state.removeProperty("bypassed_"+depthId,nullptr);if(lfo){const auto range=flexibleTargetList[size_t(target)].parameter->getNormalisableRange();state.getParameter(modulationPolarityId(source,slot))->setValueNotifyingHost(range.start<0&&range.end>0?1:0);}activate();return true;}return false;
}
juce::String SpaceInfinityProcessor::modulationDepthFor(const juce::String& description,const juce::String& parameter)const{
    const bool amp=description=="INFINITY:ENV:0",performance=description.startsWith("INFINITY:PERFORMANCE:"),lfo=description.startsWith("INFINITY:LFO:"),macro=description.startsWith("INFINITY:MACRO:");if(!amp&&!performance&&!lfo&&!macro)return {};
    const int n=description.fromLastOccurrenceOf(":",false,false).getIntValue();if(n<0||n>(macro?3:2))return {};
    if(performance||amp){const int old=performanceTarget(parameter);for(int slot=0;old>0&&slot<3;++slot)if(int(state.getRawParameterValue(modulationRouteId(amp?7:n,slot,false))->load())==old)return modulationRouteId(amp?7:n,slot,true);}
    const int source=amp?9:macro&&n==3?10:n+(performance?6:lfo?3:0),target=flexibleTargetIndex(parameter);if(target<0)return {};for(int slot=0;slot<16;++slot)if(flexibleSourceTarget(source,slot)==target)return flexibleDepthId(source,slot);return {};
}
void SpaceInfinityProcessor::prepareWorkflow(double rate){const char* detailIds[]{"analogueOscDrift","analogueThermal","analogueFilterSpread","analogueEnvSpread","analogueVoiceSpread","analoguePulseDrift","analogueVCADrive","analogueAsymmetry","analogueMemory","analogueCoupling"};for(int i=0;i<10;++i){analogueDetails[size_t(i)].reset(rate,.025);analogueDetails[size_t(i)].setCurrentAndTargetValue(param("engineMode")<.5f&&param("analogueLabEnabled")>.5f?param(detailIds[i]):0);}const char* panIds[]{"osc1Pan","osc2Pan","subPan","noisePan","samplePan"};for(size_t i=0;i<sourcePans.size();++i){sourcePans[i].reset(rate,.012);sourcePans[i].setCurrentAndTargetValue(param(panIds[i]));}boardDrift.reset(0x8ab75du);
appliedPresetFxOrder=presetFxOrderBits.load();presetFxTransition.reset(rate,.005);presetFxTransition.setCurrentAndTargetValue(1);for(auto& head:effectScopeHead)head.store(0);for(auto& stage:effectScopeRing)for(auto& channel:stage)for(auto& sample:channel)sample.store(0);
for(auto& comparison:fxComparisons)comparison.prepare(rate);delayWetEQ.prepare(rate);reverbWetEQ.prepare(rate);smoothFlanger.prepare(rate);workflowDry.setSize(2,juce::jmax(1,maximumHostBlock*renderOversampling));const bool enabled[]{param("compEnabled")>.5f,param("delayEnabled")>.5f,param("convolverEnabled")>.5f,param("gateEnabled")>.5f||param("pumpEnabled")>.5f,param("chorusEnabled")>.5f,param("flangerEnabled")>.5f&&param("flanger")>0,param("phaserEnabled")>.5f&&param("phaser")>0,param("reverbEnabled")>.5f,param("distEnabled")>.5f};
for(size_t i=0;i<fxGain.size();++i){auto& g=fxGain[i];g.reset(rate,.025);const float db=param(("fxOutput"+juce::String(int(i))).toRawUTF8());g.setCurrentAndTargetValue(studioSignalFlow.load()&&enabled[i]?(db<=-24?0:juce::Decibels::decibelsToGain(db)):1);}for(auto& p:fxPeak)p.store(0);for(auto& p:fxClip)p.store(false);
    const float values[]{juce::Decibels::decibelsToGain(param("osc1Gain"))*(param("osc1Enabled")>.5f?1:0),juce::Decibels::decibelsToGain(param("osc2Gain"))*(param("osc2Enabled")>.5f?1:0),param("mix"),param("noiseLevel"),param("subLevel")*(param("subEnabled")>.5f?1:0),param("routeA"),param("routeB"),param("routeSub"),param("routeNoise"),param("res")};for(int i=0;i<10;++i){liveGains[size_t(i)].reset(rate,.005);liveGains[size_t(i)].setCurrentAndTargetValue(values[i]);}}
void SpaceInfinityProcessor::configureWetEQ(){
    studio::WetEQ* effects[]{&delayWetEQ,&reverbWetEQ};
    for(size_t effect=0;effect<wetEQParameters.size();++effect){
        std::array<float,9> values{};
        for(size_t field=0;field<values.size();++field)
            values[field]=readParameter(wetEQParameters[effect][field]);
        effects[effect]->configure(values);
    }
}
void SpaceInfinityProcessor::beginEffect(int index,const juce::AudioBuffer<float>& audio){
    if(!fxCompare[size_t(index)].load()){fxInputEnergy[size_t(index)]=0;return;}
    double energy=0;for(int ch=0;ch<2;++ch)for(int n=0;n<audio.getNumSamples();++n){const double x=audio.getSample(ch,n);energy+=x*x;}
    fxInputEnergy[size_t(index)]=energy/juce::jmax(1,audio.getNumSamples()*2);
}
void SpaceInfinityProcessor::finishEffect(int index,juce::AudioBuffer<float>& audio,bool enabled){
    auto& g=fxGain[size_t(index)];const float db=readParameter(fxOutputParameters[size_t(index)]);
    g.setTargetValue(enabled?(db<=-24?0:juce::Decibels::decibelsToGain(db)):1);
    double energy=0;if(enabled&&fxCompare[size_t(index)].load())for(int ch=0;ch<2;++ch)for(int i=0;i<audio.getNumSamples();++i){const double v=audio.getSample(ch,i);energy+=v*v;}
    energy*=double(g.getTargetValue())*g.getTargetValue();
    auto& match=fxComparisons[size_t(index)];match.learn(enabled&&db>-24&&fxCompare[size_t(index)].load(),fxInputEnergy[size_t(index)],energy/juce::jmax(1,audio.getNumSamples()*2),audio.getNumSamples());
    // A disabled, fully settled slot cannot affect audio. Avoid measuring
    // the same dry block once per dormant effect (especially at 4x rate).
    // Visible scopes still receive their signal, including during bypass.
    const bool watched=effectScopeViewers[size_t(index)].load(std::memory_order_relaxed)>0;
    if(!enabled&&!watched&&!g.isSmoothing()&&g.getCurrentValue()==1&&match.isUnity()){
        fxPeak[size_t(index)].store(0,std::memory_order_relaxed);
        fxClip[size_t(index)].store(false,std::memory_order_relaxed);
        return;
    }
    float peak=0;
    if(!g.isSmoothing()&&g.getCurrentValue()==1&&match.isUnity()){
        for(int ch=0;ch<2;++ch){
            const auto range=juce::FloatVectorOperations::findMinAndMax(
                audio.getReadPointer(ch),audio.getNumSamples());
            peak=std::max({peak,-range.getStart(),range.getEnd()});
        }
    }else{
        for(int i=0;i<audio.getNumSamples();++i){
            const float gain=g.getNextValue()*match.next();
            for(int ch=0;ch<2;++ch){
                const float value=audio.getSample(ch,i)*gain;
                audio.setSample(ch,i,value);
                peak=std::max(peak,std::abs(value));
            }
        }
    }
    auto old=fxPeak[size_t(index)].load();while(peak>old&&!fxPeak[size_t(index)].compare_exchange_weak(old,peak)){}if(peak>=1)fxClip[size_t(index)].store(true);
    if(effectScopeViewers[size_t(index)].load(std::memory_order_relaxed)>0){auto& ring=effectScopeRing[size_t(index)];unsigned head=effectScopeHead[size_t(index)].load(std::memory_order_relaxed);for(int n=0;n<audio.getNumSamples();n+=juce::jmax(1,renderOversampling),++head)for(int ch=0;ch<2;++ch)ring[size_t(ch)][head&511].store(audio.getSample(ch,n),std::memory_order_relaxed);effectScopeHead[size_t(index)].store(head,std::memory_order_release);}
}

sampleassist::Suggestion SpaceInfinityProcessor::analyseSample(){
    std::shared_ptr<const juce::AudioBuffer<float>> audio;double rate=0;float onset=0;unsigned revision=0;int source=int(state.getRawParameterValue("source")->load());
    {const juce::SpinLock::ScopedLockType lock(sampleLock);const auto& sample=sampleForSource(source);audio=sample.audio;rate=sample.sampleRate;onset=sample.view.onset;revision=sampleRevision;}
    auto result=sampleassist::analyse(*audio,rate,onset);result.revision=revision;result.source=source;return result;
}
bool SpaceInfinityProcessor::applySampleSuggestion(const sampleassist::Suggestion& s,bool root,bool loop){
    {const juce::SpinLock::ScopedLockType lock(sampleLock);if(s.revision!=sampleRevision||s.source!=int(state.getRawParameterValue("source")->load())||(userSample(s.source)&&!importedRegions.empty()))return false;}
    const auto set=[this](const char* id,float value){auto* p=state.getParameter(id);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(value));p->endChangeGesture();};
    if(root&&s.note>=0&&s.confidence>=.8f)set("sampleRoot",float(s.note));
    if(loop&&s.loop){set("sampleStart",s.start);set("sampleEnd",s.end);set("sampleLoopFade",s.fadeMs);set("sampleLoop",1);}
    return true;
}

std::vector<std::pair<int,juce::String>> SpaceInfinityProcessor::availableFlexibleTargets()const{
    std::vector<std::pair<int,juce::String>> entries;for(size_t i=0;i<flexibleTargetList.size();++i){const auto& t=flexibleTargetList[i];if(!t.suiteOffset||spaceStack->modulationTargetAvailable(t.id))entries.emplace_back(int(i),t.name);}return entries;
}


float SpaceInfinityProcessor::arpNoteGate(int step)const{step=juce::jlimit(0,15,step);const float value=arpNoteGates[size_t(step)].load(std::memory_order_relaxed);return value>0?value:infinity::trancearp::patterns[size_t(juce::jlimit(0,99,int(state.getRawParameterValue("tranceArpPreset")->load())))].gates[size_t(step)];}
void SpaceInfinityProcessor::setArpNoteGate(int step,float factor){step=juce::jlimit(0,15,step);factor=std::isfinite(factor)?juce::jlimit(.01f,32.f,factor):1.f;arpNoteGates[size_t(step)].store(factor,std::memory_order_relaxed);state.state.setProperty("arpStepGate"+juce::String(step),factor,nullptr);}
infinity::trancearp::Settings SpaceInfinityProcessor::arpSettings()const{
    infinity::trancearp::Settings s;s.enabled=param("tranceArpEnabled")>.5f;if(!s.enabled)return s;
    s.preset=juce::jlimit(0,99,int(param("tranceArpPreset")));s.latch=param("tranceArpLatch")>.5f;s.host=param("tranceArpClock")<.5f;s.swing=param("tranceArpSwing");s.seed=uint32_t(param("tranceArpSeed"));s.chord=param("tranceArpNoteMode")>.5f;s.pitchClassChord=circuitVoicing.load(std::memory_order_relaxed);s.custom=param("tranceArpCustom")>.5f;
    s.rate=int(param("patternRate"));s.order=int(param("arpOrder"));s.octaves=int(param("arpOctaves"));s.length=int(param("sequenceLength"));s.gate=param("patternGate");
    for(int i=0;i<16;++i){s.phrase.notes[size_t(i)]=int(readParameter(arpStepParameters[size_t(i)][0]));s.phrase.velocity[size_t(i)]=readParameter(arpStepParameters[size_t(i)][1])>.5f?readParameter(arpStepParameters[size_t(i)][2]):0;}
    for(int i=0;i<16;++i)s.phrase.gates[size_t(i)]=arpNoteGate(i);
    return s;
}
void SpaceInfinityProcessor::writeArpPhrase(const infinity::trancearp::Phrase& phrase){
    const auto write=[this](juce::String id,float value){if(auto* p=state.getParameter(id)){p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(value));p->endChangeGesture();}};
    for(int i=0;i<16;++i){write("stepPitch"+juce::String(i),float(phrase.notes[size_t(i)]));write("stepVelocity"+juce::String(i),phrase.velocity[size_t(i)]>0?phrase.velocity[size_t(i)]:.7f);write("stepOn"+juce::String(i),phrase.velocity[size_t(i)]>0?1.f:0.f);setArpNoteGate(i,phrase.gates[size_t(i)]>0?phrase.gates[size_t(i)]:arpNoteGate(i));}write("tranceArpCustom",1);
}
void SpaceInfinityProcessor::loadArpPattern(int index){index=juce::jlimit(0,99,index);writeArpPhrase(infinity::trancearp::original(index));const auto& pattern=infinity::trancearp::patterns[size_t(index)];
    const auto write=[this](const char* id,float value){auto* p=state.getParameter(id);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(value));p->endChangeGesture();};
    write("tranceArpPreset",float(index));write("patternRate",float(pattern.rate));write("patternGate",pattern.gate);write("arpOrder",0);write("arpOctaves",1);write("sequenceLength",16);
}
void SpaceInfinityProcessor::generateArpVariation(){auto s=arpSettings();if(!s.enabled){s.preset=int(param("tranceArpPreset"));s.seed=uint32_t(param("tranceArpSeed"));s.custom=param("tranceArpCustom")>.5f;for(int i=0;i<16;++i){s.phrase.notes[size_t(i)]=int(readParameter(arpStepParameters[size_t(i)][0]));s.phrase.velocity[size_t(i)]=readParameter(arpStepParameters[size_t(i)][1])>.5f?readParameter(arpStepParameters[size_t(i)][2]):0;}}
    writeArpPhrase(infinity::trancearp::variation(s.custom?s.phrase:infinity::trancearp::original(s.preset),s.preset,s.seed,param("tranceArpVariation")));
    auto* seed=state.getParameter("tranceArpSeed");seed->beginChangeGesture();seed->setValueNotifyingHost(seed->convertTo0to1(float(s.seed%65535+1)));seed->endChangeGesture();
}


