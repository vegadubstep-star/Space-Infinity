#include "PluginProcessor.h"
#include "CustomTableQuality.h"
#include <cstring>
std::array<float,infinity::Wavetable::points> SpaceInfinityProcessor::tableFrame(int index){
    const auto table=wavetableForDisplay();
    return table->frames[size_t(juce::jlimit(0,table->count-1,index))];
}
int SpaceInfinityProcessor::tableFrameCount(){return wavetableForDisplay()->count;}
void SpaceInfinityProcessor::publishRenderTable(std::shared_ptr<const infinity::Wavetable> table,
                                                  std::shared_ptr<const infinity::CustomTableQuality>& quality,
                                                  bool samplesChanged){
    writerRenderTable.table=std::move(table);
    writerRenderTable.quality.swap(quality);
    publishMediaSnapshot(samplesChanged);
}
void SpaceInfinityProcessor::modifyTable(const std::function<bool(infinity::Wavetable&)>& edit){
    uint64_t revision=0;
    auto next=[&]{const juce::SpinLock::ScopedLockType lock(sampleLock);revision=tableRevision;return wavetable;}();
    if(!edit(next))return;
    auto quality=infinity::CustomTableQuality::build(next);
    auto display=std::make_shared<const infinity::Wavetable>(next);
    {const juce::ScopedLock snapshotLock(mediaSnapshotLock);
        const juce::SpinLock::ScopedLockType lock(sampleLock);
        if(revision!=tableRevision)return; // A newer load/edit owns the published bank.
        wavetable=next;publishRenderTable(display,quality);++tableRevision;
        display=std::atomic_exchange(&displayWavetable,std::move(display));
    } // Old quality storage is released here, outside the audio-visible lock.
}
void SpaceInfinityProcessor::editTableFrame(int index,const std::array<float,infinity::Wavetable::points>& frame){
    modifyTable([&](infinity::Wavetable& next){
        if(index<0||index>=next.count)return false;
        auto& target=next.frames[size_t(index)];float mean=0;
        for(size_t i=0;i<target.size();++i){target[i]=std::isfinite(frame[i])?juce::jlimit(-1.0f,1.0f,frame[i]):0;mean+=target[i]/float(target.size());}
        for(auto& value:target)value=juce::jlimit(-1.0f,1.0f,value-mean);
        return true;
    });
}
void SpaceInfinityProcessor::addTableFrame(int copyFrom){
    modifyTable([&](infinity::Wavetable& next){if(next.count>=infinity::Wavetable::maxFrames)return false;
        next.frames[size_t(next.count)]=next.frames[size_t(juce::jlimit(0,next.count-1,copyFrom))];++next.count;return true;});
}
void SpaceInfinityProcessor::removeTableFrame(int index){
    modifyTable([&](infinity::Wavetable& next){if(next.count<=1||index<0||index>=next.count)return false;
        for(int i=index;i<next.count-1;++i)next.frames[size_t(i)]=next.frames[size_t(i+1)];--next.count;return true;});
}
juce::Result SpaceInfinityProcessor::importWavetable(const juce::File& file,int frameSize){
    if(frameSize!=512&&frameSize!=1024&&frameSize!=2048)return juce::Result::fail("Select 512, 1024 or 2048 samples per frame.");
    if(file.getSize()>16*1024*1024)return juce::Result::fail("Wavetable WAV must be under 16 MB.");
    juce::WavAudioFormat format;std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(file.createInputStream().release(),true));
    if(!reader||reader->numChannels!=1||reader->lengthInSamples<frameSize||reader->lengthInSamples%frameSize!=0||reader->lengthInSamples/frameSize>64)
        return juce::Result::fail("Choose a mono WAV of 1–64 complete frames matching the selected frame size.");
    juce::AudioBuffer<float> audio(1,int(reader->lengthInSamples));
    if(!reader->read(&audio,0,audio.getNumSamples(),0,true,false))return juce::Result::fail("Cannot decode wavetable.");
    infinity::Wavetable next;next.count=audio.getNumSamples()/frameSize;
    std::unique_ptr<juce::dsp::FFT> resampler;
    std::vector<float> spectrum(size_t(frameSize*2));
    if(frameSize>infinity::Wavetable::points)resampler=std::make_unique<juce::dsp::FFT>(frameSize==1024?10:11);
    for(int frame=0;frame<next.count;++frame){
        float mean=0,peak=0,sourcePeak=0;auto& table=next.frames[size_t(frame)];
        std::fill(spectrum.begin(),spectrum.end(),0);
        for(int i=0;i<frameSize;++i){const float x=audio.getSample(0,frame*frameSize+i);
            if(!std::isfinite(x))return juce::Result::fail("Wavetable contains invalid samples.");sourcePeak=std::max(sourcePeak,std::abs(x));spectrum[size_t(i)]=x;}
        if(resampler){
            resampler->performRealOnlyForwardTransform(spectrum.data());
            for(int bin=infinity::Wavetable::points/2;bin<=frameSize/2;++bin){spectrum[size_t(bin*2)]=0;spectrum[size_t(bin*2+1)]=0;}
            resampler->performRealOnlyInverseTransform(spectrum.data());
        }
        for(int i=0;i<infinity::Wavetable::points;++i){const float v=spectrum[size_t(i*frameSize/infinity::Wavetable::points)];table[size_t(i)]=v;mean+=v/infinity::Wavetable::points;}
        for(auto& v:table){v-=mean;peak=std::max(peak,std::abs(v));}
        if(resampler&&double(peak)<=double(sourcePeak)*1.e-6)table.fill(0); // Do not amplify FFT residue from a rejected frame.
        else if(peak>0)for(auto& v:table)v/=peak;
    }
    installOscillatorATable(next);
    return juce::Result::ok();
}

void SpaceInfinityProcessor::installOscillatorATable(const infinity::Wavetable& next){
    auto quality=infinity::CustomTableQuality::build(next);
    auto display=std::make_shared<const infinity::Wavetable>(next);
    {
        const juce::ScopedLock snapshotLock(mediaSnapshotLock);
        const juce::SpinLock::ScopedLockType lock(sampleLock);
        wavetable=next;
        publishRenderTable(display,quality);
        ++tableRevision;
        display=std::atomic_exchange(&displayWavetable,std::move(display));
    }
    auto* wave=state.getParameter("wave");
    wave->setValueNotifyingHost(wave->convertTo0to1(30));
    state.getParameter("cleanVCO")->setValueNotifyingHost(1);
    state.getParameter("source")->setValueNotifyingHost(0);
}

namespace {
double capturePeriod(const std::vector<float>& data,double rate){
    // Compare several pitch periods in a short, energetic part of the source.
    const int stride=std::max(1,int(rate/12000.));
    const int count=int(data.size())/stride;
    const int minLag=std::max(3,int(rate/stride/2200.));
    const int maxLag=std::min(count/3,int(rate/stride/32.));
    if(maxLag<=minLag+2)return 0;
    const int window=std::min(1536,count-maxLag-1);
    int anchor=0;
    double energy=0;
    for(int split=0;split<=6;++split){
        const int start=(count-maxLag-1-window)*split/6;
        double power=0;
        for(int i=0;i<window;++i){
            const auto x=data[size_t((start+i)*stride)];
            power+=double(x)*x;
        }
        if(power>energy){energy=power;anchor=start;}
    }
    if(energy<1.e-7)return 0;
    std::vector<double> score(size_t(maxLag+1),0.);
    for(int lag=minLag;lag<=maxLag;++lag){
        double dot=0,other=0;
        for(int i=0;i<window;++i){
            const double x=data[size_t((anchor+i)*stride)];
            const double y=data[size_t((anchor+i+lag)*stride)];
            dot+=x*y;other+=y*y;
        }
        score[size_t(lag)]=dot/std::sqrt(std::max(1.e-20,energy*other));
    }
    const double best=*std::max_element(score.begin()+minLag,score.end());
    const double threshold=std::max(.83,best*.97);
    for(int lag=minLag+1;lag<maxLag;++lag){
        const auto left=score[size_t(lag-1)],peak=score[size_t(lag)],right=score[size_t(lag+1)];
        if(peak>=threshold&&peak>=left&&peak>=right){
            const double curvature=2*(2*peak-left-right);
            const double offset=curvature>1.e-9?std::clamp((right-left)/curvature,-.5,.5):0;
            return (lag+offset)*stride;
        }
    }
    return 0;
}
}

juce::Result SpaceInfinityProcessor::captureWavetableFromSample(const juce::File& file){
    Sample captured;
    if(file==juce::File{}){
        const juce::SpinLock::ScopedLockType lock(sampleLock);
        const auto selected=int(state.getRawParameterValue("source")->load());
        captured=sampleForSource(selected==0?3:selected);
    }else{
        juce::WavAudioFormat format;
        std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(file.createInputStream().release(),true));
        if(!reader||reader->numChannels<1||reader->numChannels>2||reader->sampleRate<8000||reader->sampleRate>192000)
            return juce::Result::fail("Choose a mono or stereo WAV at 8 to 192 kHz.");
        captured.sampleRate=reader->sampleRate;
        const int length=int(std::min<juce::int64>(reader->lengthInSamples,juce::int64(captured.sampleRate*4)));
        captured.audio->setSize(int(reader->numChannels),length);
        if(length<16||!reader->read(captured.audio.get(),0,length,0,true,reader->numChannels>1))
            return juce::Result::fail("The sample is too short or could not be decoded.");
    }
    const double rate=captured.sampleRate;
    if(rate<8000||rate>192000||captured.audio->getNumChannels()<1)
        return juce::Result::fail("Load a sample in Oscillator A or choose a WAV.");
    const int length=std::min(captured.audio->getNumSamples(),int(rate*4));
    if(length<16)return juce::Result::fail("The sample is too short to capture.");
    const auto* left=captured.audio->getReadPointer(0);
    const auto* right=captured.audio->getReadPointer(captured.audio->getNumChannels()>1?1:0);
    std::vector<float> mono(size_t(length),0.f);
    double sum=0,peak=0,leftPower=0,rightPower=0,monoPower=0;
    for(int i=0;i<length;++i){
        if(!std::isfinite(left[i])||!std::isfinite(right[i]))
            return juce::Result::fail("The sample contains invalid audio.");
        const float value=.5f*(left[i]+right[i]);
        mono[size_t(i)]=value;
        leftPower+=double(left[i])*left[i];rightPower+=double(right[i])*right[i];monoPower+=double(value)*value;
    }
    if(monoPower<.001*std::max(leftPower,rightPower))
        std::copy_n(leftPower>=rightPower?left:right,length,mono.begin());
    for(float v:mono)sum+=v;
    const float mean=float(sum/length);
    for(auto& v:mono){v-=mean;peak=std::max(peak,double(std::abs(v)));}
    if(peak<.0001)return juce::Result::fail("The sample has no usable waveform.");

    constexpr int points=infinity::Wavetable::points;
    const double detected=capturePeriod(mono,rate);
    const double period=detected>0?detected:(length<rate*.045?double(length-1):std::min(rate*.012,double(length-1)));
    const int margin=int(std::ceil(period));
    const int available=std::max(0,length-margin-1);
    infinity::Wavetable next;
    next.count=std::clamp(int(available/period)+1,1,24);
    int frames=0;
    for(int n=0;n<next.count;++n){
        const double start=double(available)*n/std::max(1,next.count-1);
        auto& frame=next.frames[size_t(frames)];
        float average=0,max=0;
        const auto sampleAt=[&](double pos){
            const int i=std::clamp(int(pos),0,length-2);
            return mono[size_t(i)]+float(pos-i)*(mono[size_t(i+1)]-mono[size_t(i)]);
        };
        const float seam=sampleAt(start+period)-sampleAt(start);
        for(int i=0;i<points;++i){
            const double phase=double(i)/points;
            float v=sampleAt(start+phase*period)-float((phase-.5)*seam);
            if(detected==0&&length>=rate*.045)
                v*=float(std::min({1.,phase*12,(1-phase)*12}));
            frame[size_t(i)]=v;
            average+=v/points;
        }
        for(auto& v:frame){v-=average;max=std::max(max,std::abs(v));}
        if(max<float(peak*.003))continue;
        for(auto& v:frame)v*=.92f/max;
        if(frames>0){
            int bestShift=0;
            double best=-1.e30;
            const auto& previous=next.frames[size_t(frames-1)];
            const auto compare=[&](int shift){
                double similarity=0;
                for(int i=0;i<points;i+=4)similarity+=previous[size_t(i)]*frame[size_t((i+shift+points)%points)];
                if(similarity>best){best=similarity;bestShift=shift;}
            };
            for(int shift=0;shift<points;shift+=8)compare(shift);
            const int coarse=bestShift;
            for(int shift=coarse-7;shift<=coarse+7;++shift)compare(shift);
            bestShift=(bestShift+points)%points;
            std::rotate(frame.begin(),frame.begin()+bestShift,frame.end());
        }
        ++frames;
    }
    if(!frames)return juce::Result::fail("The sample has no usable waveform.");
    next.count=frames;
    installOscillatorATable(next);
    state.getParameter("osc1Enabled")->setValueNotifyingHost(1);
    state.getParameter("wavetableScan")->setValueNotifyingHost(0);
    return juce::Result::ok();
}
juce::Result SpaceInfinityProcessor::exportWavetable(const juce::File& file){
    const auto snapshot=wavetableForDisplay();
    juce::AudioBuffer<float> audio(1,snapshot->count*infinity::Wavetable::points);
    for(int frame=0;frame<snapshot->count;++frame)audio.copyFrom(0,frame*infinity::Wavetable::points,snapshot->frames[size_t(frame)].data(),infinity::Wavetable::points);
    juce::TemporaryFile temporary(file);auto stream=temporary.getFile().createOutputStream();
    if(!stream)return juce::Result::fail("Cannot create WAV.");
    juce::WavAudioFormat format;std::unique_ptr<juce::AudioFormatWriter> writer(format.createWriterFor(stream.get(),44100,1,24,{},0));
    if(!writer)return juce::Result::fail("Cannot create WAV writer.");stream.release();
    if(!writer->writeFromAudioSampleBuffer(audio,0,audio.getNumSamples()))return juce::Result::fail("Cannot write WAV.");
    writer.reset();return temporary.overwriteTargetFileWithTemporary()?juce::Result::ok():juce::Result::fail("Cannot save WAV.");
}
juce::Result SpaceInfinityProcessor::importImpulse(const juce::File& file){
    juce::MemoryBlock bytes;
    if(file.getSize()>4*1024*1024||!file.loadFileAsData(bytes))return juce::Result::fail("Choose a WAV impulse response up to 4 MB / 4 seconds.");
    juce::WavAudioFormat format;std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(new juce::MemoryInputStream(bytes,false),true));
    if(!reader||reader->numChannels<1||reader->numChannels>2||reader->sampleRate<8000||reader->sampleRate>192000||reader->lengthInSamples<1||reader->lengthInSamples>reader->sampleRate*4)
        return juce::Result::fail("Choose a mono/stereo WAV impulse response up to 4 seconds.");
    state.getParameter("irPreset")->setValueNotifyingHost(0);
    state.state.setProperty("impulseName",file.getFileName(),nullptr);
    const auto result=queueImpulse(bytes);if(result.failed())return result;
    state.getParameter("convolverEnabled")->setValueNotifyingHost(1);return juce::Result::ok();
}
juce::Result SpaceInfinityProcessor::queueImpulse(const juce::MemoryBlock& bytes){
    if(bytes.getSize()){juce::WavAudioFormat format;std::unique_ptr<juce::AudioFormatReader> r(format.createReaderFor(new juce::MemoryInputStream(bytes,false),true));
        if(!r||r->numChannels<1||r->numChannels>2||r->sampleRate<8000||r->sampleRate>192000||r->lengthInSamples<1||r->lengthInSamples>r->sampleRate*4)return juce::Result::fail("Invalid impulse response.");}
    {const juce::ScopedLock lock(impulseSourceLock);impulseBytes=bytes;}
    impulseRequest.fetch_add(1,std::memory_order_relaxed);rebuildImpulse();return juce::Result::ok();
}

juce::Result SpaceInfinityProcessor::loadBankPreset(int index){
    const auto& entries=library->entries();if(index<0||index>=int(entries.size()))return juce::Result::fail("Select a preset.");
    const auto entry=entries[size_t(index)];
    {const juce::ScopedValueSetter<bool> loading(comparisonSwitching,true);
    if(entry.factory>=0&&entry.file.isEmpty())loadPreset(entry.factory);
    else {juce::MemoryBlock bytes;const auto result=library->read(index,bytes);if(result.failed())return result;setStateInformation(bytes.getData(),int(bytes.getSize()));}
    replacePresetEffectsWithRack();
    state.state.setProperty("creator",entry.creator,nullptr);state.state.setProperty("tags",entry.tags,nullptr);state.state.setProperty("presetDisplayName",entry.name,nullptr);state.state.setProperty("presetKey",entry.key,nullptr);}
    if(!comparisonSwitching)captureComparisonBaseline();return juce::Result::ok();
}
juce::Result SpaceInfinityProcessor::saveNewPreset(const juce::String& name){
    if(comparisonOriginal)compareOriginalPreset(false);
    state.state.setProperty("presetDisplayName",name,nullptr);juce::MemoryBlock bytes;getStateInformation(bytes);juce::String key;
    const auto result=library->add(name,bytes,key);if(result.wasOk()){state.state.setProperty("presetKey",key,nullptr);captureComparisonBaseline();}return result;
}
juce::Result SpaceInfinityProcessor::replaceBankPreset(int index){
    if(comparisonOriginal)compareOriginalPreset(false);
    juce::MemoryBlock bytes;getStateInformation(bytes);const auto result=library->replace(index,bytes);if(result.wasOk()){state.state.setProperty("presetKey",library->entries()[size_t(index)].key,nullptr);captureComparisonBaseline();}return result;
}

namespace {
juce::Result writePresetFile(const juce::File& file,const juce::MemoryBlock& bytes){
    juce::TemporaryFile temporary(file);
    if(!temporary.getFile().replaceWithData(bytes.getData(),bytes.getSize())||!temporary.overwriteTargetFileWithTemporary())
        return juce::Result::fail("Cannot save the preset in that folder. Check the folder permissions and free space.");
    return juce::Result::ok();
}
constexpr auto polishedFolderFile="polished-export-folder.txt";
}

juce::File SpaceInfinityProcessor::polishedPresetFolder() const {
    const auto path=library->folder().getChildFile(polishedFolderFile).loadFileAsString();
    return juce::File::isAbsolutePath(path)?juce::File(path):juce::File{};
}

juce::Result SpaceInfinityProcessor::setPolishedPresetFolder(const juce::File& folder){
    if(!folder.isDirectory()||!folder.hasWriteAccess())
        return juce::Result::fail("Choose a folder you can write to.");
    const auto ready=library->folder().createDirectory();
    if(ready.failed())return ready;
    juce::TemporaryFile preference(library->folder().getChildFile(polishedFolderFile));
    if(!preference.getFile().replaceWithText(folder.getFullPathName())||!preference.overwriteTargetFileWithTemporary())
        return juce::Result::fail("Cannot remember the polished preset folder.");
    return juce::Result::ok();
}

juce::Result SpaceInfinityProcessor::exportPolishedPreset(){
    const auto key=selectedPresetKey();
    const auto index=library->indexForKey(key);
    if(index<0||library->entries()[size_t(index)].factory==0)
        return juce::Result::fail("Load a preset to polish, then save it.");
    if(!key.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")||key.length()>111)
        return juce::Result::fail("This preset does not have a valid export ID.");
    const auto folder=polishedPresetFolder();
    if(!folder.isDirectory())
        return juce::Result::fail("Choose an existing polished preset folder.");
    const auto ready=PresetLibrary::prepareProcessLock(library->folder(),"PolishedExport");
    if(ready.failed())return ready;
    juce::InterProcessLock lock(PresetLibrary::processLockName(library->folder(),"PolishedExport"));
    if(!lock.enter(1500))return juce::Result::fail("Another instance is saving a polished preset. Try again.");
    const juce::ScopeGuard unlock{[&]{lock.exit();}};
    const auto file=folder.getChildFile(key+".sipreset");
    constexpr int maxPresetBytes=512*1024*1024;
    juce::MemoryBlock bytes;
    if(file.exists()){
        if(!file.existsAsFile()||file.isSymbolicLink()||file.getSize()>maxPresetBytes||!file.loadFileAsData(bytes))
            return juce::Result::fail("Cannot replace the existing file in the polished preset folder.");
        const auto prior=getXmlFromBinary(bytes.getData(),int(bytes.getSize()));
        if(!prior||!prior->hasTagName("PARAMETERS")||prior->getStringAttribute("polishedSourceKey")!=key)
            return juce::Result::fail("That filename belongs to another file. Choose a different export folder.");
    }
    getStateInformation(bytes);
    if(bytes.getSize()>maxPresetBytes)return juce::Result::fail("The preset is too large to export.");
    const auto xml=getXmlFromBinary(bytes.getData(),int(bytes.getSize()));
    if(!xml||!xml->hasTagName("PARAMETERS"))return juce::Result::fail("Cannot read the current preset state.");
    xml->setAttribute("polishedSourceKey",key);
    xml->setAttribute("presetKey",key);
    copyXmlToBinary(*xml,bytes);
    return writePresetFile(file,bytes);
}

juce::Result SpaceInfinityProcessor::exportPreset(const juce::File& file,bool overwrite){
    if(!file.hasFileExtension("sipreset")||file.isDirectory())return juce::Result::fail("Choose a .sipreset filename.");
    if(!file.getParentDirectory().isDirectory())return juce::Result::fail("The selected folder does not exist.");
    if(file.existsAsFile()&&!overwrite)return juce::Result::fail("A preset with that filename already exists.");
    juce::MemoryBlock bytes;getStateInformation(bytes);
    const auto result=writePresetFile(file,bytes);
    if(result.wasOk())lastPresetExportFolder=file.getParentDirectory();
    return result;
}

juce::Result SpaceInfinityProcessor::hybridisePresets(int a,int b,float blend){
    juce::MemoryBlock original,first,second;getStateInformation(original);auto r=loadBankPreset(a);if(r.failed())return r;getStateInformation(first);r=loadBankPreset(b);if(r.failed()){setStateInformation(original.getData(),int(original.getSize()));return r;}getStateInformation(second);auto xa=juce::AudioProcessor::getXmlFromBinary(first.getData(),int(first.getSize())),xb=juce::AudioProcessor::getXmlFromBinary(second.getData(),int(second.getSize()));setStateInformation(first.getData(),int(first.getSize()));blend=juce::jlimit(0.0f,1.0f,blend);const float parentGain=param("gain"),parentTrim=param("presetTrim");
    for(auto* parameter:getParameters())if(auto* p=dynamic_cast<juce::RangedAudioParameter*>(parameter)){const auto id=p->paramID;if(id=="source"||id.startsWith("sample")||id.startsWith("grain")||id.startsWith("ir")||id=="convolverEnabled"||id.startsWith("osc1")||id=="wave"||id=="wavetableScan"||id=="engineMode")continue;auto* left=xa->getChildByAttribute("id",id);auto* right=xb->getChildByAttribute("id",id);if(!left||!right)continue;const float x=float(left->getDoubleAttribute("value")),y=float(right->getDoubleAttribute("value"));float value=x+(y-x)*blend;if(dynamic_cast<juce::AudioParameterChoice*>(p)||dynamic_cast<juce::AudioParameterBool*>(p)||dynamic_cast<juce::AudioParameterInt*>(p))value=blend>.5f?y:x;if(id=="osc2Wave"&&int(value)==31)value=x;if((id.containsIgnoreCase("frequency")||id=="cutoff"||id.containsIgnoreCase("decay")||id.containsIgnoreCase("release")||id.containsIgnoreCase("attack"))&&x>0&&y>0)value=std::exp(std::log(x)*(1-blend)+std::log(y)*blend);p->setValueNotifyingHost(p->convertTo0to1(value));}
    const auto set=[this](const char* id,float value){auto* p=state.getParameter(id);p->setValueNotifyingHost(p->convertTo0to1(value));};set("patternMode",0);set("gateEnabled",0);set("pumpEnabled",0);set("gain",parentGain);set("presetTrim",juce::jlimit(-24.0f,24.0f,parentTrim-6));set("levelMatch",0);state.state.setProperty("presetKey","HYBRID",nullptr);state.state.setProperty("presetDisplayName","Hybrid - "+library->entries()[size_t(a)].name+" + "+library->entries()[size_t(b)].name,nullptr);state.state.setProperty("tags","Hybrid, "+library->entries()[size_t(a)].tags+", "+library->entries()[size_t(b)].tags,nullptr);resetVoicesRequested.store(true);return juce::Result::ok();
}

void SpaceInfinityProcessor::captureComparisonBaseline(){
    if(comparisonSwitching)return;
    comparisonOriginal=false;comparisonEdited.reset();getStateInformation(comparisonBaseline);
}
bool SpaceInfinityProcessor::compareOriginalPreset(bool original){
    if(original==comparisonOriginal)return true;
    if(!comparisonBaseline.getSize())captureComparisonBaseline();
    if(original)getStateInformation(comparisonEdited);
    const auto& bytes=original?comparisonBaseline:comparisonEdited;if(!bytes.getSize())return false;
    comparisonSwitching=true;setStateInformation(bytes.getData(),int(bytes.getSize()));comparisonSwitching=false;comparisonOriginal=original;
    return true;
}
void SpaceInfinityProcessor::keepComparedPreset(){comparisonOriginal=false;captureComparisonBaseline();}

