#include <JuceHeader.h>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <memory>
#include <string>
#include <iomanip>
static void require(bool ok,const char* s) { if(!ok) throw std::runtime_error(s); }
int main(int argc,char** argv) {
    try {
        require(argc==5,"usage: host capture|restore installed-bundle state-prefix output-prefix");
        juce::ScopedJuceInitialiser_GUI gui;
        juce::AudioPluginFormatManager manager;
        manager.addDefaultFormats();
        juce::OwnedArray<juce::PluginDescription> found;
        const auto bundle=juce::File(juce::String::fromUTF8(argv[2]));
        require(bundle.isDirectory(),"installed VST3 bundle missing");
        for(int n=0;n<manager.getNumFormats();++n) {
            auto* fmt=manager.getFormat(n);
            if(fmt->getName()=="VST3")fmt->findAllTypesForFile(found,bundle.getFullPathName());
        }
        require(found.size()==1,"expected a single exported VST3 instrument");
        juce::String error;
        auto plugin=manager.createPluginInstance(*found[0],48000.0,256,error);
        if(!plugin)throw std::runtime_error(error.toStdString());
        auto params=plugin->getParameters();
        require(params.size()>50,"unexpected parameter inventory");
        const auto output=juce::String::fromUTF8(argv[4]);
        auto stateFile=[](const juce::String& prefix){return juce::File(prefix+".state");};
        auto valuesFile=[](const juce::String& prefix){return juce::File(prefix+".values");};
        const auto operation=juce::String::fromUTF8(argv[1]);
        // VST3 hosts queue automation until the next process call. Prepare
        // before setting sentinels, then flush real event-free processing
        // blocks before reading/serializing the processor's state.
        plugin->prepareToPlay(48000.0,256);
        juce::AudioBuffer<float> audio(juce::jmax(2,plugin->getTotalNumOutputChannels()),256);
        juce::MidiBuffer midi;
        const auto flush=[&]{for(int n=0;n<4;++n){audio.clear();midi.clear();plugin->processBlock(audio,midi);}};
        juce::StringArray rows;
        if(operation=="capture") {
            std::vector<int> sentinels;
            for(int i=0;i<params.size();++i) {
                auto* p=params[i];
                auto name=p->getName(256).toLowerCase();
                if(name.contains("detune")||name.contains("unison")||name.contains("width")||
                   name.contains("release")||name.contains("cutoff")) {
                    if(p->isAutomatable()&&!p->isMetaParameter()) {
                        float target=.73f;
                        const int steps=p->getNumSteps();
                        // This VST3 reports the two APVTS 1..16 integer unison
                        // counts as continuous host parameters. Use the exact
                        // normalized value of 8 (7/15), not fractional 0.73.
                        if(name=="oscillator 1 unison"||name=="oscillator 2 unison")
                            target=7.f/15.f;
                        else if(p->isDiscrete()&&steps>1&&steps<1000000)
                            target=std::round(target*float(steps-1))/float(steps-1);
                        p->setValueNotifyingHost(target);
                        sentinels.push_back(i);
                    }
                }
            }
            flush();
            for(int i:sentinels){
                auto* p=params[i];
                const auto name=p->getName(256).toLowerCase();
                if(name=="oscillator 1 unison"||name=="oscillator 2 unison")
                    require(std::abs(p->getValue()-7.f/15.f)<=1.e-5f,"eight-voice sentinel not set exactly");
                rows.add(juce::String(i)+"\t"+p->getName(256)+"\t"+juce::String(p->getValue(),9));
            }
            require(rows.size()>=5,"too few actual project-state sentinel parameters");
        } else {
            require(operation=="restore","invalid operation");
            const auto input=juce::String::fromUTF8(argv[3]);
            juce::MemoryBlock state;
            require(stateFile(input).loadFileAsData(state)&&state.getSize()>0,"missing old project-state blob");
            plugin->setStateInformation(state.getData(),int(state.getSize()));
            flush();
            rows.addLines(valuesFile(input).loadFileAsString());
            rows.removeEmptyStrings();
            require(rows.size()>=5,"missing prior state parameter sentinels");
            int mismatches=0;
            for(auto& line:rows) {
                juce::StringArray fields;
                fields.addTokens(line,"\t","");
                require(fields.size()==3,"invalid prior sentinel");
                const int index=fields[0].getIntValue();
                require(index>=0&&index<params.size(),"parameter index changed");
                auto* p=params[index];
                require(p->getName(256)==fields[1],"parameter mapping changed");
                if(std::abs(p->getValue()-fields[2].getFloatValue())>1.e-5f){
                    ++mismatches;
                    std::cerr<<"STATE MISMATCH index="<<index<<" name="<<p->getName(256)
                             <<std::setprecision(9)<<" expected="<<fields[2].getFloatValue()
                             <<" actual="<<p->getValue()<<" steps="<<p->getNumSteps()
                             <<" discrete="<<p->isDiscrete()<<std::endl;
                }
            }
            require(mismatches==0,"project sentinel restore mismatch");
        }
        juce::MemoryBlock saved;
        plugin->getStateInformation(saved);
        require(saved.getSize()>0,"empty project state");
        require(stateFile(output).replaceWithData(saved.getData(),saved.getSize()),"state output failed");
        require(valuesFile(output).replaceWithText(rows.joinIntoString("\n")+"\n"),"sentinel output failed");
        double power=0;
        for(int i=0;i<32;++i) {
            audio.clear();midi.clear();
            if(i==0)midi.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
            if(i==24)midi.addEvent(juce::MidiMessage::noteOff(1,60),0);
            plugin->processBlock(audio,midi);
            for(int ch=0;ch<2;++ch)for(int j=0;j<audio.getNumSamples();++j) {
                float x=audio.getSample(ch,j);require(std::isfinite(x),"non-finite VST3 audio");power+=double(x)*x;
            }
        }
        require(power>1.e-12,"installed plugin produced no audible signal");
        plugin->releaseResources();plugin.reset();
        std::cout<<"INSTALLED VST3 STATE PASS "<<operation<<" sentinels="<<rows.size()<<" state_bytes="<<saved.getSize()<<" power="<<power<<std::endl;
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"INSTALLED VST3 STATE FAIL: "<<e.what()<<std::endl;
        return 1;
    }
}
