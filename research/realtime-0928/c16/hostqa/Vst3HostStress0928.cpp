// DRAFT: separate executable hosts the actual built VST3 bundle via JUCE.
// Never link SpaceInfinity itself into this target. No audio-device or DAW
// claim. Native compilation and actual parameter mapping still require CI.
#include <JuceHeader.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {
using Clock=std::chrono::steady_clock;
using Instance=juce::AudioPluginInstance;
struct Setting {const char* name;float value;const char* display=nullptr;};
juce::AudioProcessorParameter& parameter(Instance& p,const char* name){
    juce::AudioProcessorParameter* result=nullptr;
    for(auto* candidate:p.getParameters()){
        if(candidate->getName(128).equalsIgnoreCase(name)){
            if(result)throw std::runtime_error(std::string("ambiguous host parameter: ")+name);
            result=candidate;
        }
    }
    if(!result)throw std::runtime_error(std::string("missing host parameter: ")+name);
    return *result;
}
void apply(Instance& p,const Setting& s){
    auto& par=parameter(p,s.name);
    float target=s.value;
    // Resolve discrete options using actual VST3 wrapper display/step
    // count. Never silently send 37/51 to a different host map.
    if(s.display){
        const int steps=par.getNumSteps();
        if(steps<2||steps>512)throw std::runtime_error(std::string("cannot resolve discrete parameter: ")+s.name);
        int match=-1;
        for(int i=0;i<steps;++i)if(par.getText(float(i)/float(steps-1),128).trim().equalsIgnoreCase(s.display)){
            if(match>=0)throw std::runtime_error(std::string("ambiguous discrete display: ")+s.name);
            match=i;
        }
        if(match<0)throw std::runtime_error(std::string("missing discrete display: ")+s.name+" / "+s.display);
        target=float(match)/float(steps-1);
    }
    par.beginChangeGesture();par.setValueNotifyingHost(target);par.endChangeGesture();
    if(std::abs(par.getValue()-target)>1.e-5f)
        throw std::runtime_error(std::string("VST3 normalized parameter set mismatch: ")+s.name);
    if(s.display&&!par.getText(par.getValue(),128).trim().equalsIgnoreCase(s.display))
        throw std::runtime_error(std::string("VST3 parameter display mismatch: ")+s.name+
            " observed "+par.getText(par.getValue(),128).toStdString());
}
std::vector<Setting> settings(int waveform){
    // Names/ranges checked against C16 PluginProcessor::makeLayout;
    // verify actual wrapper presentation and readback before accepting rows.
    std::vector<Setting> s{
      {"COMPRESSOR Enabled",0},{"DELAY Enabled",0},{"CHORUS Enabled",0},
      {"REVERB Enabled",0},{"FLANGER Enabled",0},{"PHASER Enabled",0},
      {"EQ Enabled",0},{"Convolver Enabled",0},{"Distortion Enabled",0},
      {"Trance gate enabled",0},{"Sidechain enabled",0},{"Trance arpeggiator enabled",0},
      {"LFO 1 Enabled",0},{"LFO 2 Enabled",0},{"LFO 3 Enabled",0},
      {"Legacy Vibrato Enabled",0},{"LFO Depth",0},{"Noise Level",0},
      {"Sub enabled",0},{"Sub Sine Level",0},{"Analogue component controls",0},
      {"Sample oscillator layer",0},{"Filter Level Match",0},{"Pre-filter Drive",0},
      {"Drive",0},{"Voice life",0},{"Oscillator Melt",0},{"Low Weight",0},
      {"Sound Source",0,"Synth"},{"Voice Mode",0,"Poly"},{"Overall Engine Mode",0,"Analogue"},
      {"Oscillator 1 Enabled",1},{"Oscillator 2 Enabled",1},
      {"Oscillator 1 Unison",1,"16"},{"Oscillator 2 Unison",1,"16"},
      {"Oscillator 1 Retrigger Phase",1},{"Oscillator 2 Retrigger Phase",1},
      {"Oscillator 1 Warp",0,"Off"},{"Oscillator 2 Warp",0,"Off"},
      {"Oscillator 1 Width",.9f},{"Oscillator 2 Width",.9f},
      {"Oscillator 1 Unison Blend",.75f},{"Oscillator 2 Unison Blend",.75f},
      {"Oscillator A Detune",.75f},{"Oscillator B Detune",.75f},
      {"Manual aligned unison controls",1},{"Independent Unison",1},
      {"Ensemble unison",1},{"Clean base saw/pulse VCO",1},
      {"Signature Sound",.65f},{"Timed Amp Envelope",1},{"12 second pad envelopes",1},
      {"De-click protection",1},{"Amp Sustain",1},{"Attack",.025f},
      {"Release",.65f},{"Layer Mix",.5f},{"Output",.125f},
      {"Filter Cutoff",(12000.f-80.f)/(16000.f-80.f)},
      {"Velocity to Volume",0},{"Motion to Cutoff",0},
      {"Filter Envelope Amount",.5f},{"Pitch Envelope Amount",.5f},
      {"Oscillator A pan",.44f},{"Oscillator B pan",.56f},
      {"Oscillator 2 Waveform",0,"Follow Osc 1"},
      {"Oscillator",0.f,waveform==0?"Saw":"Parabolic"}
    };return s;
}
std::unique_ptr<Instance> load(juce::AudioPluginFormatManager& fm,const juce::PluginDescription& desc,int rate,int block){
    juce::String error;auto p=fm.createPluginInstance(desc,rate,block,error);
    if(!p)throw std::runtime_error("Could not instantiate actual VST3: "+error.toStdString());
    if(!p->acceptsMidi()||p->getTotalNumOutputChannels()!=2)
        throw std::runtime_error("unexpected plugin I/O");
    return p;
}
struct Result{
    std::vector<double> elapsed,lateness,slack;
    double peak=0,energy=0;
    unsigned misses=0,scheduledMisses=0,blocks=0;
    bool failed=false;
    std::string failure;
};
double percentile(std::vector<double> v,double q){
    std::sort(v.begin(),v.end());return v.at(std::min(v.size()-1,size_t(std::ceil(q*double(v.size()))-1)));
}
double average(const std::vector<double>& v){return std::accumulate(v.begin(),v.end(),0.)/double(v.size());}
double ms(Clock::duration d){return std::chrono::duration<double,std::milli>(d).count();}
Result play(std::vector<std::unique_ptr<Instance>>& instances,int rate,int block,int notes,bool automate,bool overlap){
    Result r; const int frames=rate*6,blocks=(frames+block-1)/block;
    r.elapsed.reserve(blocks);r.lateness.reserve(blocks);r.slack.reserve(blocks);
    std::vector<juce::AudioBuffer<float>> buffers;buffers.reserve(instances.size());
    for(const auto& p:instances)buffers.emplace_back(std::max(p->getTotalNumInputChannels(),p->getTotalNumOutputChannels()),block);
    juce::MidiBuffer midi;midi.ensureSize(8192);
    std::vector<juce::MidiBuffer> perInstanceEvents(instances.size());
    for(auto& e:perInstanceEvents)e.ensureSize(8192);
    const int chord[]{36,43,48,51,55,58,60,63};int shift=0;
    auto& da=parameter(*instances.front(),"Oscillator A Detune");
    auto& db=parameter(*instances.front(),"Oscillator B Detune");
    const auto nominal=std::chrono::duration<double>(double(block)/rate);
    const double deadline=1000.*block/rate;
    const auto epoch=Clock::now()+std::chrono::milliseconds(100);
    int nextChange=rate/4;
    for(int i=0;i<blocks;++i){
        const auto scheduled=epoch+std::chrono::duration_cast<Clock::duration>(nominal*i);
        const auto due=epoch+std::chrono::duration_cast<Clock::duration>(nominal*(i+1));
        std::this_thread::sleep_until(scheduled);
        // At actual MIDI sample offsets, no early voice/tail reduction.
        midi.clear();
        if(i==0)for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOn(1,chord[n],.8f),0);
        if(overlap&&nextChange<(i+1)*block&&nextChange<rate*5){
            const int offset=std::clamp(nextChange-i*block,0,block-1);
            for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOff(1,chord[n]+shift),offset);
            shift=(shift+2)%7;
            for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOn(1,chord[n]+shift,.8f),std::min(block-1,offset+1));
            nextChange+=rate/4;
        }
        if(i*block<=rate*5&&rate*5<(i+1)*block)
            for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOff(1,chord[n]+shift),rate*5-i*block);
        if(automate&&i%3==0){
            const float v=.5f+.5f*float(std::sin(double(i)*.07));
            // Host block-rate automation through VST3 wrapper. NOT claimed
            // to be arbitrary intra-block IParamValueQueue automation.
            da.setValueNotifyingHost(v);db.setValueNotifyingHost(1-v);
        }
        // Host copies inputs into preallocated buffers OUTSIDE callback timing;
        // absolute scheduled slack still includes the setup cost.
        for(size_t n=0;n<instances.size();++n){
            buffers[n].clear();perInstanceEvents[n].clear();
            perInstanceEvents[n].addEvents(midi,0,block,0);
        }
        const auto start=Clock::now();
        for(size_t n=0;n<instances.size();++n)
            instances[n]->processBlock(buffers[n],perInstanceEvents[n]);
        const auto end=Clock::now();
        const auto elapsed=ms(end-start),late=ms(start-scheduled),slack=ms(due-end);
        r.elapsed.push_back(elapsed);r.lateness.push_back(late);r.slack.push_back(slack);
        r.misses+=(elapsed>deadline);r.scheduledMisses+=(slack<0);++r.blocks;
        for(const auto& b:buffers)for(int c=0;c<2;++c)for(int k=0;k<block;++k){
            const double x=b.getSample(c,k);
            if(!std::isfinite(x))throw std::runtime_error("nonfinite actual VST3 output");
            r.peak=std::max(r.peak,std::abs(x));r.energy+=x*x;
        }
    }
    if(r.peak<=1.e-6||r.peak>1.01)throw std::runtime_error("actual VST3 output silent or outside expected safety bounds");
    return r;
}
}
int main(int argc,char** argv){
    try{
        if(argc!=4)throw std::runtime_error("usage: Vst3HostStress0928 actual-bundle.vst3 results-directory headless|editor");
        const std::string section=argv[3];if(section!="headless"&&section!="editor")throw std::runtime_error("invalid test section");
        juce::ScopedJuceInitialiser_GUI gui;
        const juce::File bundle(juce::String::fromUTF8(argv[1]));
        const juce::File output(juce::String::fromUTF8(argv[2]));output.createDirectory();
        if(!bundle.exists())throw std::runtime_error("missing built VST3 bundle");
        juce::AudioPluginFormatManager fm;fm.addDefaultFormats();
        juce::OwnedArray<juce::PluginDescription> descriptions;
        for(int i=0;i<fm.getNumFormats();++i)if(fm.getFormat(i)->getName()=="VST3")
            fm.getFormat(i)->findAllTypesForFile(descriptions,bundle.getFullPathName());
        if(descriptions.size()!=1)throw std::runtime_error("expected one actual VST3 descriptor, not a linked processor");
        const auto desc=*descriptions[0];
        std::ofstream out(output.getChildFile(juce::String("hosted-vst3-callbacks-")+juce::String(section)+".csv").getFullPathName().toStdString());
        out<<std::setprecision(12)<<"rate,block,wave,notes,instances,overlap,automation,editor,callbacks,avg_ms,p50_ms,p95_ms,p99_ms,p999_ms,max_ms,deadline_ms,process_misses,scheduled_misses,p99_start_late_ms,p999_start_late_ms,worst_slack_ms,peak,rms\n";
        struct Case{int rate,block,wave,notes,count;bool overlap,automate,editor;};
        std::vector<Case> cases;
        for(int rate:{44100,48000,96000})for(int block:{64,128,256,512})
            for(int wave:{0,37})cases.push_back({rate,block,wave,8,1,true,false,false});
        cases.push_back({48000,128,0,8,1,true,true,false});
        cases.push_back({48000,128,37,8,1,true,true,false});
        cases.push_back({48000,128,0,8,1,true,false,true});
        cases.push_back({48000,128,37,8,1,true,false,true});
        cases.push_back({48000,128,0,4,2,true,false,false});
        cases.push_back({48000,128,37,4,2,true,false,false});
        cases.erase(std::remove_if(cases.begin(),cases.end(),[&](const Case& c){return c.editor!=(section=="editor");}),cases.end());
        std::ofstream inventory(output.getChildFile(juce::String("host-parameter-inventory-")+juce::String(section)+".tsv").getFullPathName().toStdString());
        bool first=true;unsigned casesWithMisses=0,casesWithProcessMisses=0,casesWithScheduledMisses=0;
        for(const auto& c:cases){
            std::vector<std::unique_ptr<Instance>> instances;
            for(int i=0;i<c.count;++i){
                auto p=load(fm,desc,c.rate,c.block);
                if(first){for(auto* q:p->getParameters())inventory<<q->getName(128).toStdString()<<'\t'<<q->getNumSteps()<<'\t'<<q->getText(q->getValue(),128).toStdString()<<'\n';first=false;}
                // Constructor's init preset resets embedded rack. All legacy
                // FX/LFO switches are explicitly set and wrapper-readback
                // checked. Internal active tap/release counts remain a
                // separate instrumented native-core gate, not inferred.
                for(const auto& s:settings(c.wave))apply(*p,s);
                p->prepareToPlay(c.rate,c.block);
                juce::AudioBuffer<float> priming(std::max(p->getTotalNumInputChannels(),p->getTotalNumOutputChannels()),c.block);
                juce::MidiBuffer silence;priming.clear();p->processBlock(priming,silence);
                instances.push_back(std::move(p));
            }
            juce::MemoryBlock state;instances.front()->getStateInformation(state);
            if(state.getSize()==0)throw std::runtime_error("actual VST3 state missing");
            // Restore actual plugin chunk on an independent bundle instance.
            auto restored=load(fm,desc,c.rate,c.block);
            restored->setStateInformation(state.getData(),int(state.getSize()));
            restored->prepareToPlay(c.rate,c.block);
            juce::AudioBuffer<float> priming(std::max(restored->getTotalNumInputChannels(),restored->getTotalNumOutputChannels()),c.block);
            juce::MidiBuffer silence;priming.clear();restored->processBlock(priming,silence);
            for(const auto& s:settings(c.wave)){
                const auto a=parameter(*instances.front(),s.name).getValue(),b=parameter(*restored,s.name).getValue();
                if(std::abs(a-b)>1.e-5f)throw std::runtime_error(std::string("VST3 state roundtrip mismatch: ")+s.name);
            }
            restored->releaseResources();restored.reset();
            std::unique_ptr<juce::AudioProcessorEditor> editor;
            if(c.editor){
                editor.reset(instances.front()->createEditorIfNeeded());
                if(!editor)throw std::runtime_error("actual VST3 editor creation failed");
                editor->addToDesktop(0);editor->setVisible(true);
                if(!editor->isShowing())throw std::runtime_error("actual VST3 editor peer not showing");
            }
            std::atomic<bool> done{false};Result r;
            std::thread audio([&]{try{r=play(instances,c.rate,c.block,c.notes,c.automate,c.overlap);}catch(const std::exception& e){r.failed=true;r.failure=e.what();}catch(...){r.failed=true;r.failure="unknown hosted exception";}done.store(true,std::memory_order_release);});
            // GUI/UI message pump separate from the paced audio thread. No
            // assertion of actual DAW/device playback. No simulated GUI work
            // asserted if the editor did not open.
            while(!done.load(std::memory_order_acquire))
                juce::MessageManager::getInstance()->runDispatchLoopUntil(4);
            audio.join();
            if(editor){editor->setVisible(false);editor->removeFromDesktop();editor.reset();}
            if(r.failed)throw std::runtime_error(r.failure);
            for(auto& p:instances)p->releaseResources();
            out<<c.rate<<','<<c.block<<','<<c.wave<<','<<c.notes<<','<<c.count<<','<<c.overlap<<','<<c.automate<<','<<c.editor<<','<<r.blocks<<','<<average(r.elapsed);
            for(double q:{.50,.95,.99,.999,1.})out<<','<<percentile(r.elapsed,q);
            out<<','<<1000.*c.block/c.rate<<','<<r.misses<<','<<r.scheduledMisses<<','<<percentile(r.lateness,.99)<<','<<percentile(r.lateness,.999)<<','<<*std::min_element(r.slack.begin(),r.slack.end())<<','<<r.peak<<','<<std::sqrt(r.energy/(2.*c.block*r.blocks*c.count))<<'\n';out.flush();
            casesWithMisses+=(r.misses!=0||r.scheduledMisses!=0);
            casesWithProcessMisses+=(r.misses!=0);casesWithScheduledMisses+=(r.scheduledMisses!=0);
        }
        // Do not suppress actual timing failures. Strict release gate must
        // also read every row and interpret scheduler variance independently.
        std::cout<<"Hosted VST3 cases "<<cases.size()<<" with deadline or scheduler misses "<<casesWithMisses<<"; process deadline cases "<<casesWithProcessMisses<<"; scheduled slack cases "<<casesWithScheduledMisses<<'\n';
        return casesWithMisses?2:0;
    }catch(const std::exception& e){std::cerr<<"Hosted VST3 QA: "<<e.what()<<'\n';return 1;}
}
