#include "../Source/PluginEditor.h"
#include <iostream>
#include <stdexcept>
#include <vector>
#if JUCE_WINDOWS
#include <windows.h>
#include <cstdio>
#endif
namespace {
#if JUCE_WINDOWS
LONG WINAPI reportWindowsException(EXCEPTION_POINTERS* exception){char text[160]{};const int size=std::snprintf(text,sizeof(text),"Sound character Windows exception: 0x%08lx at %p\n",exception->ExceptionRecord->ExceptionCode,exception->ExceptionRecord->ExceptionAddress);DWORD written=0;WriteFile(GetStdHandle(STD_ERROR_HANDLE),text,DWORD(juce::jlimit(0,159,size)),&written,nullptr);return EXCEPTION_EXECUTE_HANDLER;}
#endif
void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void set(SpaceInfinityProcessor& p,const juce::String& id,float v){auto* a=p.state.getParameter(id);need(a!=nullptr,"parameter missing");a->setValueNotifyingHost(a->convertTo0to1(v));}
void clean(SpaceInfinityProcessor& p){p.loadPreset(0);for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","gateEnabled","pumpEnabled","eqEnabled","convolverEnabled","distEnabled","osc2Enabled","analogueLabEnabled","analogueUpgrade"})set(p,id,0);set(p,"engineMode",1);set(p,"analogueCharacter",0);set(p,"soundLife",0);set(p,"subLevel",0);set(p,"noiseLevel",0);set(p,"mix",0);set(p,"osc1PhaseReset",1);set(p,"osc1Rand",0);set(p,"osc1Unison",1);set(p,"attack",0);set(p,"ampSustain",1);set(p,"gain",.2f);set(p,"presetTrim",0);set(p,"filterEnvAmount",0);set(p,"motionDepth",0);set(p,"lfodepth",0);}
std::vector<float> render(SpaceInfinityProcessor& p,int blocks=240){p.prepareToPlay(48000,128);juce::AudioBuffer<float> audio(2,128);std::vector<float> out;for(int block=0;block<blocks;++block){juce::MidiBuffer midi;if(!block)midi.addEvent(juce::MidiMessage::noteOn(1,69,.8f),0);p.processBlock(audio,midi);for(int n=0;n<128;++n){const float x=audio.getSample(0,n);need(std::isfinite(x)&&std::abs(x)<1,"sound integration clips or is non-finite");out.push_back(x);}}return out;}
double frequency(const std::vector<float>& x){int count=0;for(size_t n=x.size()/3+1;n<x.size();++n)if(x[n-1]<=0&&x[n]>0)++count;return count*48000.0/(x.size()-x.size()/3);}
juce::Component* named(juce::Component& c,const juce::String& name){if(c.getName()==name)return &c;for(auto* child:c.getChildren())if(auto* found=named(*child,name))return found;return nullptr;}
}
int runSoundCharacterSmoke(){try{
 std::cout<<std::unitbuf;
#if JUCE_WINDOWS
 ULONG guarantee=65536;SetThreadStackGuarantee(&guarantee);SetUnhandledExceptionFilter(reportWindowsException);
#endif
 // Measure unwanted non-harmonic energy in the actual single-voice
 // stereo difference signal, after host-rate downsampling.
 auto widthProbe=std::make_unique<SpaceInfinityProcessor>();
 const bool nativeCandidate=widthProbe->nativeEdgeQualityRequestedForTesting();
 bool nativeRelativeGate=true;
 const auto widthAliases=[&](int shape,bool corrected,bool manual,int rateFactor,bool coherent=false){
     widthProbe->useRateArchitectureForTesting(rateFactor);widthProbe->useNativeEdgeQualityForTesting(rateFactor==1);
     clean(*widthProbe);set(*widthProbe,"manualUnison",manual?1.f:0.f);set(*widthProbe,"cleanVCO",corrected?1.f:0.f);set(*widthProbe,"wave",float(shape));
     // Saved pre-0.9.14 projects retain their phase-offset width path.
     // Test its alias protection independently of the new centred voicing.
     juce::MemoryBlock legacy;widthProbe->getStateInformation(legacy);auto xml=juce::AudioProcessor::getXmlFromBinary(legacy.getData(),int(legacy.getSize()));xml->setAttribute("circuitVoicingRevision",0);juce::AudioProcessor::copyXmlToBinary(*xml,legacy);widthProbe->setStateInformation(legacy.getData(),int(legacy.getSize()));
     set(*widthProbe,"osc1Width",1);set(*widthProbe,"routeA",0);set(*widthProbe,"drive",0);set(*widthProbe,"detune",0);
     set(*widthProbe,"wavetableScan",0);
     // The original 3520 Hz/8192 Hann capture has nonharmonic leakage
     // even for a mathematically perfect oscillator (~1e-6). Preserve it
     // as the legacy gate and native absolute 4x comparison. For the
     // native relative gate, tune 0.124% lower, exactly bin 600, and
     // remove intentional pitch motion, as in AnalogueExpansion.
     if(coherent){
        for(auto id:{"signatureVoicing","soundLife","osc1Rand","ensembleUnison","analogueLabEnabled","osc1Tune","osc1Detune","pitchEnvAmount","pitchBend"})set(*widthProbe,id,0);
        set(*widthProbe,"concertPitch",439.453125f);
     }
     widthProbe->prepareToPlay(48000,128);
     std::array<float,16384> fftData{};int sample=0;
     for(int block=0;block<160;++block){juce::AudioBuffer<float> audio(2,128);juce::MidiBuffer midi;
         if(block==0)midi.addEvent(juce::MidiMessage::noteOn(1,105,.8f),0);
         widthProbe->processBlock(audio,midi);
         if(block>=96)for(int n=0;n<128;++n){const float phase=float(sample)/8191;
             fftData[size_t(sample++)]=(audio.getSample(0,n)-audio.getSample(1,n))*(coherent?1.f:(.5f-.5f*std::cos(phase*juce::MathConstants<float>::twoPi)));}
     }
     juce::dsp::FFT fft(13);fft.performFrequencyOnlyForwardTransform(fftData.data());double unwanted=0,total=0;
     for(int bin=8;bin<4096;++bin){const double hz=bin*48000.0/8192,nearest=std::round(hz/3520)*3520;
         const double power=double(fftData[size_t(bin)])*fftData[size_t(bin)];total+=power;if(coherent?(std::min)(bin%600,600-bin%600)>1:std::abs(hz-nearest)>40)unwanted+=power;}
     need(total>1.e-6,"single-voice width is silent");return unwanted/total;
 };
 // Retain the original legacy raw-versus-clean 4x comparison exactly.
 // Retain the original non-coherent 4x test and threshold, and the
 // absolute native comparisons against it. A separate coherent capture
 // applies the exact same native relative gate to actual nonharmonic
 // energy, not the Hann window's demonstrated harmonic leakage floor.
 // Also require the coherent 4x legacy gate and native absolute gates.
 for(bool manual:{false,true})for(int shape:{0,1}){const double raw=widthAliases(shape,false,manual,4),cleaned=widthAliases(shape,true,manual,4);
     std::cout<<"Stereo width alias fraction 4x manual "<<manual<<" shape "<<shape<<": "<<raw<<" -> "<<cleaned<<std::endl;
     need(cleaned<raw*.65,"single-voice Width reintroduces oscillator aliasing");
     if(nativeCandidate){const double nativeRaw=widthAliases(shape,false,manual,1),nativeClean=widthAliases(shape,true,manual,1);
        std::cout<<"Stereo width native raw/clean "<<nativeRaw<<" / "<<nativeClean<<" vs clean 4x "<<cleaned<<std::endl;
        const double refRaw=widthAliases(shape,false,manual,4,true),refClean=widthAliases(shape,true,manual,4,true);
        const double coherentRaw=widthAliases(shape,false,manual,1,true),coherentClean=widthAliases(shape,true,manual,1,true);
        std::cout<<"Coherent Width shape "<<shape<<" manual "<<manual<<": 4x "<<refRaw<<" -> "<<refClean
                 <<"; native "<<coherentRaw<<" -> "<<coherentClean<<std::endl;
        need(refClean<refRaw*.65,"coherent legacy Width relative gate");
        need(coherentRaw<refRaw*.65&&coherentClean<refRaw*.65&&coherentRaw<=refClean&&coherentClean<=refClean,
             "coherent native Width exceeds established clean 4x alias quality");
        nativeRelativeGate=nativeRelativeGate&&(coherentClean<coherentRaw*.65);
        need(nativeRaw<raw*.65&&nativeClean<raw*.65&&nativeRaw<=cleaned&&nativeClean<=cleaned,
             "native Width alias energy exceeds the established clean 4x reference");}
 }
 widthProbe->useRateArchitectureForTesting(nativeCandidate?1:4);widthProbe->useNativeEdgeQualityForTesting(nativeCandidate);
 // A single new voice must remain centred at every Width setting. Adding
 // unison voices or a stereo effect is what opens its stereo field.
 for(bool manual:{false,true})for(int shape:{0,1}){
     clean(*widthProbe);set(*widthProbe,"manualUnison",manual?1.f:0.f);set(*widthProbe,"wave",float(shape));set(*widthProbe,"osc1Width",1);set(*widthProbe,"routeA",0);set(*widthProbe,"drive",0);widthProbe->prepareToPlay(48000,128);
     double sideEnergy=0,total=0;for(int block=0;block<96;++block){juce::AudioBuffer<float> audio(2,128);juce::MidiBuffer midi;if(!block)midi.addEvent(juce::MidiMessage::noteOn(1,69,.8f),0);widthProbe->processBlock(audio,midi);for(int n=0;n<128;++n){const double l=audio.getSample(0,n),r=audio.getSample(1,n);sideEnergy+=(l-r)*(l-r);total+=l*l+r*r;}}
     need(total>1e-6&&sideEnergy<total*1e-10,"New single-voice width creates imbalance or silence");
 }
 widthProbe.reset();
 std::cout<<"Sound character: filter renders"<<std::endl;
 auto p=std::make_unique<SpaceInfinityProcessor>();clean(*p);set(*p,"cutoff",1000);set(*p,"res",.8f);double previous=0;
 for(int mode=7;mode<15;++mode){set(*p,"characterFilterMode",float(mode-6));need(p->filterSelection()==mode,"extended filter selection");const auto audio=render(*p,80);double energy=0;for(auto x:audio)energy+=x*x;need(energy>1.e-7,"new filter is silent in actual synth");previous+=energy;}
 need(previous>0,"no new filter audio");auto* legacyFilter=dynamic_cast<juce::AudioParameterChoice*>(p->state.getParameter("filterMode"));need(legacyFilter&&legacyFilter->choices.size()==7&&legacyFilter->convertTo0to1(6)==1,"legacy filter automation range changed");set(*p,"characterFilterMode",0);set(*p,"filterMode",5);need(p->filterSelection()==5,"original filter automation no longer controls original model");
 std::cout<<"Sound character: sample fixture/import"<<std::endl;
 // A steady sine sample gives an independent octave measurement through actual import/playback.
 const auto file=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityOctave",".wav");juce::AudioBuffer<float> sine(2,48000);for(int n=0;n<48000;++n){sine.setSample(0,n,.4f*std::sin(float(n)*juce::MathConstants<float>::twoPi*440/48000));sine.setSample(1,n,sine.getSample(0,n));}
 {juce::WavAudioFormat format;std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());auto writer=std::unique_ptr<juce::AudioFormatWriter>(format.createWriterFor(stream.get(),48000,2,24,{},0));need(bool(writer),"sample fixture writer");stream.release();need(writer->writeFromAudioSampleBuffer(sine,0,48000),"sample fixture write");}
 clean(*p);need(p->importSample(file).wasOk(),"sample import");file.deleteFile();set(*p,"source",3);set(*p,"sampleRoot",69);set(*p,"routeA",0);set(*p,"sampleLoop",1);set(*p,"sampleLoopFade",20);
 for(int octave:{-1,0,1,2}){set(*p,"sampleOctave",float(octave));const auto audio=render(*p);const double measured=frequency(audio),expected=440*std::exp2(octave);std::cout<<"Sampler octave "<<octave<<": "<<measured<<" Hz\n";need(std::abs(measured-expected)<4,"sampler octave does not transpose correctly");}
 // Exercise actual sample pitch through overlapping and separated note events.
 set(*p,"sampleOctave",0);set(*p,"grainOctave",0);set(*p,"release",.005f);
 const auto sampleGlide=[&](int mode,bool separated,bool reverse,bool panic,int channel=1){
     set(*p,"voiceMode",float(mode));set(*p,"glideTime",.12f);set(*p,"sampleReverse",reverse?1.f:0.f);p->prepareToPlay(48000,128);
     juce::AudioBuffer<float> block(2,128);std::vector<float> early,late;
     for(int b=0;b<420;++b){juce::MidiBuffer midi;
         if(b==0)midi.addEvent(juce::MidiMessage::noteOn(1,69,.8f),0);
         if(b==70&&separated)midi.addEvent(juce::MidiMessage::noteOff(1,69),0);
         if(b==90&&panic)midi.addEvent(juce::MidiMessage::allSoundOff(1),0);
         if(b==100)midi.addEvent(juce::MidiMessage::noteOn(channel,81,.8f),0);
         p->processBlock(block,midi);for(int n=0;n<128;++n){const auto x=block.getSample(0,n);need(std::isfinite(x)&&std::abs(x)<1,"sample portamento audio clips");if(b>=101&&b<109)early.push_back(x);if(b>=360)late.push_back(x);}
     }
     const double opening=frequency(early),ending=frequency(late);
     std::cout<<"Sample portamento mode "<<mode<<" gap "<<separated<<" reverse "<<reverse<<" panic "<<panic<<" channel "<<channel<<": "<<opening<<" -> "<<ending<<" Hz\n";
     const bool slides=!panic&&channel==1&&(mode==1||!separated);
     need(slides?(opening>350&&opening<720):opening>780,"sample portamento onset/mode/reset behaviour");
     need(std::abs(ending-880)<12,"sample portamento does not reach its destination");
 };
 for(bool reverse:{false,true})for(int mode:{1,2})for(bool gap:{false,true})sampleGlide(mode,gap,reverse,false);
 sampleGlide(1,true,false,true);sampleGlide(1,true,false,false,2);
 set(*p,"source",3);set(*p,"voiceMode",0);set(*p,"glideTime",0);set(*p,"sampleReverse",0);set(*p,"sampleOctave",2);
 std::cout<<"Sound character: granular blend and state recall"<<std::endl;
 set(*p,"sampleCloudMix",.7f);set(*p,"sampleSmear",.5f);set(*p,"sampleDarken",.4f);set(*p,"grainFreeze",1);set(*p,"grainOctave",-1);render(*p);juce::MemoryBlock saved;p->getStateInformation(saved);auto recalled=std::make_unique<SpaceInfinityProcessor>();recalled->setStateInformation(saved.getData(),int(saved.getSize()));need(recalled->state.getRawParameterValue("sampleOctave")->load()==2&&recalled->state.getRawParameterValue("grainOctave")->load()==-1,"sampler pitch state recall");render(*recalled);
 std::cout<<"Sound character: sampler editor creation"<<std::endl;
 auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());
 // Source controls are refreshed by the editor timer (30 Hz). A single
 // 45ms sleep is not a guarantee that JUCE's timer thread has queued the
 // callback on a loaded CI runner. Pump pending timer callbacks within a
 // bounded deadline while requiring the same actual UI bindings.
 const auto waitForOctaves=[&](const char* first,const char* second){
     const auto deadline=juce::Time::getMillisecondCounterHiRes()+1000.0;
     while(juce::Time::getMillisecondCounterHiRes()<deadline){
         if(named(*editor,first)!=nullptr&&named(*editor,second)!=nullptr)return true;
         juce::Thread::sleep(10);juce::Timer::callPendingTimersSynchronously();
     }
     return named(*editor,first)!=nullptr&&named(*editor,second)!=nullptr;
 };
 need(waitForOctaves("Sampler octave","Granular layer octave"),"visible octave controls bind to sampler");
 set(*p,"source",0);need(waitForOctaves("Osc 1 octave","Osc 2 octave"),"oscillator octave restores on synth engine");
 // Verify both bindings point to the live synth parameters after switching.
 auto* octaveA=dynamic_cast<juce::Slider*>(named(*editor,"Osc 1 octave"));
 auto* octaveB=dynamic_cast<juce::Slider*>(named(*editor,"Osc 2 octave"));
 need(octaveA&&octaveB,"restored oscillator octave controls are sliders");
 const float octaveAOld=p->state.getRawParameterValue("osc1Octave")->load(),octaveBOld=p->state.getRawParameterValue("osc2Octave")->load();
 const float probeA=octaveAOld==1?-1.f:1.f,probeB=octaveBOld==-1?1.f:-1.f;
 octaveA->setValue(probeA,juce::sendNotificationSync);octaveB->setValue(probeB,juce::sendNotificationSync);
 need(p->state.getRawParameterValue("osc1Octave")->load()==probeA&&p->state.getRawParameterValue("osc2Octave")->load()==probeB,"restored octave controls update both oscillator host parameters");
 set(*p,"osc1Octave",octaveAOld);set(*p,"osc2Octave",octaveBOld);
 auto* porta=dynamic_cast<juce::Slider*>(named(*editor,"Portamento time"));need(porta&&bool(porta->onDragStart),"main portamento control exists");
 set(*p,"source",3);set(*p,"voiceMode",0);porta->onDragStart();need(p->state.getRawParameterValue("voiceMode")->load()==1,"sample portamento adjustment must select Mono from Poly");
 set(*p,"source",0);set(*p,"voiceMode",0);porta->onDragStart();need(p->state.getRawParameterValue("voiceMode")->load()==2,"oscillator portamento adjustment retains Legato workflow");
 std::cout<<"Sound character: editor teardown"<<std::endl;editor.reset();
 for(const auto& panelName:juce::StringArray{"Main filter response","Sample loop controls","Granular blend controls"}){set(*p,"source",panelName=="Main filter response"?0.f:3.f);auto reopened=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());need(named(*reopened,panelName=="Main filter response"?"Osc 1 octave":"Sampler octave")!=nullptr,"reopened editor octave binding");auto* panel=named(*reopened,panelName);need(panel!=nullptr,"new edit panel exists");juce::TextButton* edit=nullptr;for(auto* child:panel->getChildren())if(auto* button=dynamic_cast<juce::TextButton*>(child))if(button->getButtonText()=="EDIT")edit=button;need(edit&&bool(edit->onClick),"panel EDIT action exists");edit->onClick();
     juce::CallOutBox* popup=nullptr;for(auto* child:reopened->getChildren())if(auto* box=dynamic_cast<juce::CallOutBox*>(child))popup=box;
     need(popup!=nullptr,"EDIT popup must be owned by the editor");
     juce::Button* bank=nullptr;PresetSelector* selector=nullptr;juce::Button* fx=nullptr;
     for(auto* child:reopened->getChildren()){
         if(auto* button=dynamic_cast<juce::Button*>(child)){if(button->getButtonText()=="BANK")bank=button;if(button->getButtonText()=="FX")fx=button;}
         if(auto* combo=dynamic_cast<PresetSelector*>(child))selector=combo;
     }
     need(bank&&selector&&fx,"preset/page navigation controls exist");bank->onClick();
     popup=nullptr;for(auto* child:reopened->getChildren())if(auto* box=dynamic_cast<juce::CallOutBox*>(child))popup=box;
     need(popup&&named(*popup,"Preset bank")&&!named(*popup,panelName),"BANK must replace sample/granular/filter popup");
     selector->beforeOpen();for(auto* child:reopened->getChildren())need(dynamic_cast<juce::CallOutBox*>(child)==nullptr,"preset dropdown must dismiss edit popup");
     edit->onClick();fx->onClick();for(auto* child:reopened->getChildren())need(dynamic_cast<juce::CallOutBox*>(child)==nullptr,"page navigation must dismiss edit popup");
     reopened.reset();}
 std::cout<<"Sound character: close/reopen passed"<<std::endl;
 std::cout<<"Sound character: voice-life renders"<<std::endl;
 clean(*p);set(*p,"wave",2);set(*p,"filterMode",1);set(*p,"cutoff",8000);const auto dry=render(*p,1000);set(*p,"soundLife",.8f);const auto life=render(*p,1000);double change=0,first=0,last=0;for(size_t n=0;n<life.size();++n){change+=std::abs(life[n]-dry[n]);if(n>24000&&n<48000)first+=life[n]*life[n];if(n>life.size()-24000)last+=life[n]*life[n];}need(change>1,"voice life does not alter sound");need(last>first*.75&&last<first*1.25,"voice life causes unwanted long volume fade");
 std::cout<<"Sound character: oscillator journeys"<<std::endl;
 clean(*p);set(*p,"routeA",0);set(*p,"routeB",0);set(*p,"wave",2);set(*p,"osc2Wave",3);set(*p,"osc2Enabled",1);set(*p,"osc2Octave",1);set(*p,"osc2PhaseReset",1);set(*p,"osc2Rand",0);set(*p,"osc2Unison",1);set(*p,"oscTransition",1);set(*p,"oscTransitionTime",.2f);
 for(int direction=0;direction<2;++direction){set(*p,"oscTransitionDirection",float(direction));const auto journey=render(*p,240);std::vector<float> opening(journey.begin(),journey.begin()+2048),ending(journey.end()-8192,journey.end());const double startHz=frequency(opening),endHz=frequency(ending);need(std::abs(startHz-(direction?880:440))<40&&std::abs(endHz-(direction?440:880))<10,"oscillator transition does not travel between the two pitches");}
 need(nativeRelativeGate,"native raw/clean Width distinction does not meet original relative alias gate");
 std::cout<<"Full synth filters, sampler octave audio/UI/recall, granular blending and stable voice-life level passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Sound character: "<<e.what()<<'\n';return 1;}}
int runLushBankSmoke(const juce::File& archive){try{
 const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityLushBank","",false);folder.createDirectory();auto p=std::make_unique<SpaceInfinityProcessor>(folder);auto& bank=p->presetBank();const auto before=bank.entries().size();int imported=0;need(bank.importBank(archive,imported).wasOk()&&imported==20&&bank.entries().size()==before+20,"20-lead import");juce::StringArray names;for(size_t i=before;i<bank.entries().size();++i){need(p->loadBankPreset(int(i)).wasOk(),"lead bank native recall");const auto& row=bank.entries()[i];need(row.creator=="Orbital Audio"&&!names.contains(row.name),"lead creator or duplicate name");names.add(row.name);need(p->state.getRawParameterValue("source")->load()==0&&p->state.getRawParameterValue("attack")->load()<=.003f,"new leads have synth/fast attack");need(p->state.getRawParameterValue("soundLife")->load()>0,"new leads include voice character");}
 need(bank.importBank(archive,imported).wasOk()&&imported==0&&bank.entries().size()==before+20,"reimport duplicates lead bank");p.reset();folder.deleteRecursively();std::cout<<"20-lead ZIP native import, metadata, character recall and repeat-import passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
