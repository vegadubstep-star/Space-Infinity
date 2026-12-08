#include "../Source/PluginProcessor.h"
#include <iostream>
#include <stdexcept>
namespace {
void need(bool b,const char* why){if(!b)throw std::runtime_error(why);}
void set(SpaceInfinityProcessor& p,const char* id,float v){auto* a=p.state.getParameter(id);need(a!=nullptr,id);a->setValueNotifyingHost(a->convertTo0to1(v));}
void wave(const juce::File& file,float hz,int root=-1){
    juce::AudioBuffer<float> b(2,24000);for(int n=0;n<b.getNumSamples();++n){b.setSample(0,n,.1f*std::sin(float(n*2*juce::MathConstants<double>::pi*hz/48000)));b.setSample(1,n,.08f*std::sin(float(n*2*juce::MathConstants<double>::pi*(hz+30)/48000)));}
    auto stream=file.createOutputStream();juce::WavAudioFormat format;juce::StringPairArray metadata;if(root>=0)metadata.set("MidiUnityNote",juce::String(root));std::unique_ptr<juce::AudioFormatWriter> w(format.createWriterFor(stream.get(),48000,2,24,metadata,0));need(bool(w),"fixture writer");stream.release();need(w->writeFromAudioSampleBuffer(b,0,b.getNumSamples()),"fixture samples");
}
std::vector<float> render(SpaceInfinityProcessor& p,int note=60,float velocity=.5f,int frames=36000,int off=-1){
    p.prepareToPlay(48000,128);juce::AudioBuffer<float> b(2,128);std::vector<float> audio;
    for(int i=0;i<frames;i+=128){juce::MidiBuffer midi;if(!i)midi.addEvent(juce::MidiMessage::noteOn(1,note,velocity),0);if(off>=i&&off<i+128)midi.addEvent(juce::MidiMessage::noteOff(1,note),off-i);p.processBlock(b,midi);
        for(int n=0;n<juce::jmin(128,frames-i);++n){const float x=b.getSample(0,n);need(std::isfinite(x)&&std::abs(x)<=1,"invalid/clipped mapped output");audio.push_back(x);}}
    return audio;
}
double tone(const std::vector<float>& a,double hz,int first=4000,int last=12000){double x=0,y=0;for(int n=first;n<last;++n){x+=a[size_t(n)]*std::cos(2*juce::MathConstants<double>::pi*hz*n/48000);y+=a[size_t(n)]*std::sin(2*juce::MathConstants<double>::pi*hz*n/48000);}return 2*std::hypot(x,y)/(last-first);}
double energy(const std::vector<float>& a,int first,int last){double e=0;for(int n=first;n<last;++n)e+=a[size_t(n)]*a[size_t(n)];return e/(last-first);}
}
int main(int argc,char** argv){juce::ScopedJuceInitialiser_GUI gui;try{
    std::vector<infinity::samplemap::Region> parsed;
    need(infinity::samplemap::parse("<global> volume=-3 <group> lovel=1 hivel=100 <region> sample=low note.wav key=C4 transpose=1 tune=2",parsed).wasOk(),"SFZ inheritance/space filenames");
    need(parsed.size()==1&&parsed[0].root==60&&parsed[0].velHigh==100&&parsed[0].tune==102,"SFZ key/tune inheritance");
    need(infinity::samplemap::parse("<region> sample=x.wav key=C4 lokey=+-2",parsed).failed(),"malformed number accepted");
    need(infinity::samplemap::parse("<region> sample=x.wav cutoff=500",parsed).failed(),"unsupported SFZ must not be silently altered");
    const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityMapped",{},false);need(folder.createDirectory().wasOk(),"temp folder");
    struct Cleanup {juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{folder};
    wave(folder.getChildFile("low note.wav"),110);wave(folder.getChildFile("high.wav"),220);wave(folder.getChildFile("strong.wav"),330);
    const auto map=folder.getChildFile("Guitar.sfz");
    const juce::String mapping="<global> loop_mode=no_loop <region> sample=low note.wav lokey=48 hikey=65 pitch_keycenter=60\n<region> sample=high.wav lokey=66 hikey=84 pitch_keycenter=72 lovel=1 hivel=90\n<region> sample=strong.wav lokey=66 hikey=84 pitch_keycenter=72 lovel=91 hivel=127";
    need(map.replaceWithText(mapping),"map fixture");auto p=std::make_unique<SpaceInfinityProcessor>(folder.getChildFile("Bank"));
    need(p->importSample(map,true).wasOk()&&p->importedSampleRegions()==3,"mapped import");need(p->getParameters().size()==10555,"host parameter compatibility");
    const auto low=render(*p);need(tone(low,110)>.02&&tone(low,220)<.002,"low note mapping");
    const auto high=render(*p,72);need(tone(high,220)>.02&&tone(high,110)<.002,"high note must choose a new recording");
    const auto strong=render(*p,72,1);need(tone(strong,330)>.02&&tone(strong,220)<.002,"velocity sample selection");
    set(*p,"source",4);need(energy(render(*p,72),4000,12000)>.000001,"mapped granular playback");set(*p,"source",3);
    set(*p,"sampleReverse",1);need(tone(render(*p,72),220)>.02,"mapped reverse playback");set(*p,"sampleReverse",0);
    need(tone(render(*p,73),220*std::exp2(1./12))>.02,"mapped root pitch");
    set(*p,"sampleOctave",1);need(tone(render(*p),220)>.02,"sample octave must choose and tune the correct region");set(*p,"sampleOctave",0);
    need(energy(render(*p,90),4000,12000)<1.e-10,"unmapped notes must remain silent");need(energy(low,27000,35000)<1.e-10,"one-shot maps must not loop their attacks");
    juce::MemoryBlock state;p->getStateInformation(state);map.deleteFile();for(auto name:{"low note.wav","high.wav","strong.wav"})folder.getChildFile(name).deleteFile();
    auto recall=std::make_unique<SpaceInfinityProcessor>(folder.getChildFile("Recall"));recall->setStateInformation(state.getData(),int(state.getSize()));need(recall->importedSampleRegions()==3,"portable mapped state");const auto restored=render(*recall,72,1);need(std::abs(tone(restored,330)-tone(strong,330))<1.e-5,"mapped recall after source files removed");
    auto invalid=juce::AudioProcessor::getXmlFromBinary(state.getData(),int(state.getSize()));invalid->getChildByName("SAMPLE_MAP")->getChildByName("REGION")->setAttribute("asset",999);juce::MemoryBlock bad;juce::AudioProcessor::copyXmlToBinary(*invalid,bad);recall->setStateInformation(bad.getData(),int(bad.getSize()));need(recall->importedSampleRegions()==3&&tone(render(*recall,72,1),330)>.02,"malformed state must preserve current instrument");
    wave(folder.getChildFile("low note.wav"),110);need(map.replaceWithText("<region> sample=low note.wav key=60 loop_mode=loop_sustain loop_start=6000 loop_end=11999 offset=2400 end=23999"),"loop map");
    need(p->importSample(map,true).wasOk(),"loop import");set(*p,"release",.5f);const auto held=render(*p,60,.5f,60000);need(energy(held,48000,56000)>.0001,"mapped sustain loop");
    const auto released=render(*p,60,.5f,60000,24000);need(energy(released,48000,56000)<1.e-9,"sustain loop must exit on note release");
    need(map.replaceWithText("<region> sample=../escape.wav key=60"),"bad map fixture");need(p->importSample(map,true).failed()&&p->importedSampleRegions()==1,"failed map import replaces current sound");
    {
        const auto file=folder.getChildFile("Loop ramp.wav");juce::AudioBuffer<float> data(1,8192);for(int n=0;n<8192;++n)data.setSample(0,n,n<4096?-.05f+.1f*n/4095:.05f);
        auto stream=file.createOutputStream();juce::WavAudioFormat format;std::unique_ptr<juce::AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,1,24,{},0));need(bool(writer),"ramp fixture writer");stream.release();writer->writeFromAudioSampleBuffer(data,0,8192);writer.reset();
        need(map.replaceWithText("<region> sample=Loop ramp.wav key=60 loop_mode=loop_continuous loop_start=0 loop_end=4095 end=8191"),"loop seam fixture");need(p->importSample(map,true).wasOk()&&p->refinedSoundEnabled(),"new imports use refined sample playback");set(*p,"sampleLoopFade",10);
        const auto refined=render(*p,60,1,60000);const auto jump=[](const auto& audio){double peak=0;for(size_t n=4096;n<audio.size();++n)peak=std::max(peak,double(std::abs(audio[n]-audio[n-1])));return peak;};
        juce::MemoryBlock current;p->getStateInformation(current);auto original=juce::AudioProcessor::getXmlFromBinary(current.getData(),int(current.getSize()));need(original->getIntAttribute("soundQualityRevision")==1,"new sound revision not saved");original->removeAttribute("soundQualityRevision");juce::MemoryBlock legacy;juce::AudioProcessor::copyXmlToBinary(*original,legacy);p->setStateInformation(legacy.getData(),int(legacy.getSize()));need(!p->refinedSoundEnabled(),"old project switched to a different sound engine");const auto previous=render(*p,60,1,60000);
        std::cout<<"Mapped loop discontinuity legacy/refined: "<<jump(previous)<<" / "<<jump(refined)<<'\n';need(jump(refined)<.001&&jump(previous)>jump(refined)*3,"mapped overlap still restarts at the wrong phase");p->setStateInformation(current.getData(),int(current.getSize()));need(p->refinedSoundEnabled(),"refined sound revision recall");
    }
    need(p->importSample(folder.getChildFile("low note.wav"),true).wasOk()&&p->importedSampleRegions()==0,"single WAV clears previous mapping");need(tone(render(*p),110)>.02,"legacy single WAV playback");
    wave(folder.getChildFile("Rooted.wav"),220,48);need(p->importSample(folder.getChildFile("Rooted.wav"),true).wasOk()&&p->state.getRawParameterValue("sampleRoot")->load()==48,"embedded WAV root note ignored");need(tone(render(*p,48),220)>.02,"embedded root transposes incorrectly");
    p->loadPreset(0);need(p->importedSampleRegions()==0,"Init retains sample map");
    if(argc>1){const auto result=p->importSample(juce::File(argv[1]),true);if(result.failed())throw std::runtime_error(result.getErrorMessage().toStdString());
        for(int note:{40,52,60,72,84})need(energy(render(*p,note),4000,12000)>1.e-7,"real guitar silent in playable register");
        std::cout<<"Real acoustic guitar imported/rendered with "<<p->importedSampleRegions()<<" regions.\n";
        if(argc>2){juce::MemoryBlock instrument;p->getStateInformation(instrument);need(juce::File(argv[2]).replaceWithData(instrument.getData(),instrument.getSize()),"guitar base state export");}
    }
    std::cout<<"Mapped sampler: key/velocity zones, roots, octave, silence gaps, one-shots, sustain loops, portable recall, malformed input and single-WAV compatibility passed.\n";return 0;
}catch(const std::exception& e){std::cerr<<"Mapped sampler: "<<e.what()<<'\n';return 1;}}
