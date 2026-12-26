#pragma once
#include "CurrentFactoryFixture.h"
#include "RtAllocationProbe.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <iterator>
#include <stdexcept>
#include <vector>
namespace padstackquick0928 {
inline int run(const juce::File& out,int mode,bool count) {
 try {
    if(mode<0||mode>3)throw std::runtime_error("pad mode");
    const bool tables=(mode&1)!=0, dependencies=(mode&2)!=0;
    auto runtime=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Infinity-pad-stack-0928",{});
    struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{runtime};
    runtime.createDirectory();out.createDirectory();
    {auto installer=std::make_unique<SpaceInfinityProcessor>(runtime,false);currentfactoryfixture::install(*installer);}
    struct Case {const char* name;int rate,block;bool wet;int motion;};
    // Quick elimination, not the dedicated beta gate: six distinct rate/block
    // configurations, dry first, then wet, real loaded factory inputs.
    const Case cases[]{
        {"First Light",44100,128,false,0},
        {"Open Water",48000,128,false,1},
        {"Analog Stratus",96000,256,false,2},
        {"Afterimage Vault",48000,256,false,1},
        {"Wide Horizon",44100,256,true,0},
        {"Silk Foundry",96000,128,true,2}
    };
    std::ofstream sum(out.getChildFile("summary.csv").getFullPathName().toStdString());
    sum<<std::setprecision(17)<<"case,name,mode,rate,block,wet,motion,wave_a,wave_b,clean,wt_spread_a,wt_spread_b,warp_a,warp_b,rack,callbacks,mean,p50,p95,p99,p999,max,deadline,misses,full_no_midi,full_misses,peak_active,peak_released,new_calls,new_bytes,delete_calls,peak,rms,correlation,max_step,physical_cached,physical_dynamic,physical_warp,custom_cached,custom_dynamic,custom_warp,legacy_raw,legacy_custom,legacy_band\n";
    for(int ci=0;ci<int(std::size(cases));++ci) {
        const auto& c=cases[ci];
        auto p=std::make_unique<SpaceInfinityProcessor>(runtime,false);
        int index=-1;
        const auto& entries=p->presetBank().entries();
        for(size_t i=0;i<entries.size();++i)if(entries[i].name==c.name) {index=int(i);break;}
        if(index<0)throw std::runtime_error(std::string("factory pad missing: ")+c.name);
        const auto entry=entries[size_t(index)];
        if(p->loadBankPreset(index).failed())throw std::runtime_error("pad preset load failure");
        auto set=[&](const juce::String& id,float value){auto* par=p->state.getParameter(id);if(!par)throw std::runtime_error(id.toStdString());par->setValueNotifyingHost(par->convertTo0to1(value));};
        auto get=[&](const juce::String& id){auto* par=p->state.getRawParameterValue(id);if(!par)throw std::runtime_error(id.toStdString());return par->load();};
        if(!c.wet){
            p->suiteFx().reset();
            for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","convolverEnabled","distEnabled","eqEnabled","gateEnabled","pumpEnabled","tranceArpEnabled","patternMode"})set(id,0);
        }
        // Explicit stress overrides only: preserve actual wave/morph/warp,
        // envelopes, filter, sub, gain, modulation, and all wet preset FX.
        for(auto id:{"osc1Enabled","osc2Enabled","manualUnison","modernUnison","ensembleUnison"})set(id,1);
        set("osc1Unison",16);set("osc2Unison",16);set("osc1Stack",0);set("osc2Stack",0);
        set("osc1Width",1);set("osc2Width",1);set("osc1Range",48);set("osc2Range",48);set("osc1Detune",1);set("osc2Detune",1);
        const auto shapeA=get("wave"),shapeB=get("osc2Wave");
        if(get("source")!=0||get("voiceMode")!=0||get("tranceArpEnabled")!=0)throw std::runtime_error("unexpected factory pad route");
        p->useRateArchitectureForTesting(4);
        p->useNativeEdgeQualityForTesting(false);
        p->useCompactNativeMipForTesting(false);
        p->useAdaptiveReleaseBudgetForTesting(false);
        p->usePadTablesForTesting(tables,count);
        p->useGuardedLegacyLodForTesting(dependencies);
        p->useLegacyDependenciesForTesting(dependencies);
        p->prepareToPlay(c.rate,c.block);
        if(p->rateArchitectureForTesting()!=4)throw std::runtime_error("wrong rate");
        juce::AudioBuffer<float> audio(2,c.block);juce::MidiBuffer midi;midi.ensureSize(4096);
        const int frames=int(3.2*c.rate), blocks=(frames+c.block-1)/c.block;
        const int trans1=int(.65*c.rate/c.block),trans2=int(1.24*c.rate/c.block),noteOff=int(2.55*c.rate/c.block);
        std::vector<double> times;times.reserve(blocks);rtalloc::Counts allocationCounts;
        struct Row{int frame,midi,active,released;double ms;};std::vector<Row> trace;trace.reserve(blocks);
        const auto basename="pad-"+juce::String(ci);
        auto stream=out.getChildFile(basename+".wav").createOutputStream();juce::WavAudioFormat fmt;
        std::unique_ptr<juce::AudioFormatWriter> writer;
        if(stream){writer.reset(fmt.createWriterFor(stream.get(),c.rate,2,24,{},0));if(writer)stream.release();}
        if(!writer)throw std::runtime_error("WAV writer");
        // State is recorded before audio; exact input identity per pass and
        // no altered factory assets. Stress overrides listed above.
        juce::MemoryBlock state;p->getStateInformation(state);
        const auto inputFile=runtime.getChildFile(entry.file);if(!inputFile.existsAsFile())throw std::runtime_error("factory input file absent");
        const auto inputHash=juce::SHA256(inputFile).toHexString();
        out.getChildFile(basename+"-input.txt").replaceWithText(entry.key+"\n"+entry.name+"\n"+inputHash+"\n");
        const int chord[]{48,51,55,58,60,63,67,70};int shift=0;
        float peak=0,maxStep=0,prevL=0,prevR=0;double sumL=0,sumR=0,cross=0;
        std::vector<float> hostPCM(size_t(blocks)*size_t(c.block)*2);
        int peakActive=0,peakReleased=0,misses=0,full=0,fullMiss=0;
        const double deadline=1000.*c.block/c.rate;
        for(int i=0;i<blocks;++i){
            midi.clear();
            if(i==trans1||i==trans2||i==noteOff)for(int note:chord)midi.addEvent(juce::MidiMessage::noteOff(1,note+shift),0);
            if(i==0||i==trans1||i==trans2){
                if(i)shift+=2;
                for(int note:chord)midi.addEvent(juce::MidiMessage::noteOn(1,note+shift,.8f),i?c.block/2:0);
            }
            if(c.motion&&i%4==0){
                const double t=double(i*c.block)/c.rate;
                const float x=float(.65+.35*std::sin(6.283185307179586*(c.motion==1?.6:17.)*t));
                set("osc1Detune",x);set("osc2Detune",1.3f-x);
            }
            const int events=midi.getNumEvents();audio.clear();
            const auto begin=std::chrono::steady_clock::now();
            {rtalloc::Scope scope(allocationCounts);p->processBlock(audio,midi);}
            const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
            auto counts=p->activeVoiceCountsForTesting();auto geometry=p->padGeometryForTesting();
            if(geometry!=std::array<int,4>{16,16,16,16})throw std::runtime_error("actual geometry not full positive 16x2");
            peakActive=std::max(peakActive,counts[0]);peakReleased=std::max(peakReleased,counts[1]);
            misses+=ms>deadline;if(counts[0]==24&&counts[1]==16&&events==0){++full;fullMiss+=ms>deadline;}
            times.push_back(ms);trace.push_back({i,events,counts[0],counts[1],ms});
            for(int j=0;j<c.block;++j){const float l=audio.getSample(0,j),r=audio.getSample(1,j);
                const size_t pos=(size_t(i)*size_t(c.block)+size_t(j))*2;hostPCM[pos]=l;hostPCM[pos+1]=r;
                if(!std::isfinite(l)||!std::isfinite(r))throw std::runtime_error("nonfinite pad audio");
                peak=std::max({peak,std::abs(l),std::abs(r)});maxStep=std::max({maxStep,std::abs(l-prevL),std::abs(r-prevR)});
                prevL=l;prevR=r;sumL+=double(l)*l;sumR+=double(r)*r;cross+=double(l)*r;
            }
            if(!writer->writeFromAudioSampleBuffer(audio,0,c.block))throw std::runtime_error("WAV write");
        }
        writer.reset();
        out.getChildFile(basename+"-float-sha.txt").replaceWithText(juce::SHA256(hostPCM.data(),hostPCM.size()*sizeof(float)).toHexString());
        if(peakActive!=24||peakReleased<16||full<10||peak<1.e-6f||allocationCounts.allocations||allocationCounts.deallocations||allocationCounts.bytes)
            throw std::runtime_error("pad overlap/RT/audio coverage incomplete: "+std::to_string(ci)+" active "+std::to_string(peakActive)+" released "+std::to_string(peakReleased)+" full "+std::to_string(full)+" allocations "+std::to_string(allocationCounts.allocations));
        const auto routes=p->padTableCountsForTesting();
        std::ofstream log(out.getChildFile(basename+"-trace.csv").getFullPathName().toStdString());
        log<<std::setprecision(17)<<"index,midi_events,active,released,milliseconds,deadline_ms\n";
        for(auto& r:trace)log<<r.frame<<','<<r.midi<<','<<r.active<<','<<r.released<<','<<r.ms<<','<<deadline<<'\n';
        if(!log)throw std::runtime_error("trace write");
        std::sort(times.begin(),times.end());auto q=[&](double x){return times[size_t(std::ceil(x*times.size()))-1];};
        sum<<ci<<','<<c.name<<','<<mode<<','<<c.rate<<','<<c.block<<','<<c.wet<<','<<c.motion<<','<<shapeA<<','<<shapeB<<','<<get("cleanVCO")<<','<<get("osc1WTSpread")<<','<<get("osc2WTSpread")<<','<<get("osc1Warp")<<','<<get("osc2Warp")<<','<<p->suiteProcessing()<<','<<times.size()<<','<<std::accumulate(times.begin(),times.end(),0.)/times.size()<<','<<q(.5)<<','<<q(.95)<<','<<q(.99)<<','<<q(.999)<<','<<times.back()<<','<<deadline<<','<<misses<<','<<full<<','<<fullMiss<<','<<peakActive<<','<<peakReleased<<','<<allocationCounts.allocations<<','<<allocationCounts.bytes<<','<<allocationCounts.deallocations<<','<<peak<<','<<std::sqrt((sumL+sumR)/(2.*blocks*c.block))<<','<<cross/std::sqrt(std::max(1.e-30,sumL*sumR))<<','<<maxStep;
        for(auto x:routes)sum<<','<<x;sum<<'\n';sum.flush();
        std::cout<<"PAD "<<ci<<' '<<c.name<<" 4x "<<c.rate<<'/'<<c.block<<" full="<<full<<" misses="<<misses<<" mode="<<mode<<std::endl;
    }
    return 0;
 }catch(const std::exception& e){std::cerr<<"pad-stack-quick: "<<e.what()<<std::endl;return 1;}
}
}
