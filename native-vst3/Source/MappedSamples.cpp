#include "PluginProcessor.h"
#include "AcousticData.h"
#include "FactoryMappedResources.h"

namespace {
constexpr size_t mapByteLimit=64*1024*1024;
juce::Result validateRegion(infinity::samplemap::Region& r,int count){
    if(r.end<0)r.end=count-1;if(r.loopEnd<0)r.loopEnd=r.end;
    if(r.offset>=r.end||r.end>=count||r.loopStart<0||r.loopEnd>r.end
        ||(r.loop&&(r.loopStart<r.offset||r.loopStart>=r.loopEnd)))
        return juce::Result::fail("SFZ start, end or loop points exceed the sample bounds.");
    return juce::Result::ok();
}
}
juce::Result SpaceInfinityProcessor::readFactorySampleMap(const juce::String& name,std::vector<MappedAsset>& assets,std::vector<infinity::samplemap::Region>& regions){
    const bool nylon=name=="Nylon";
    if(!nylon&&(!name.startsWith("Refresh_")||name.length()>80||name.containsAnyOf("./\\")))return juce::Result::fail("Unknown factory instrument map.");
    const char* resource=nylon?"Infinity_Nylon_Guitar_zip":nullptr;
    if(!nylon)for(const auto& entry:factoryMappedResources)if(name==entry.name){resource=entry.resource;break;}
    if(!resource)return juce::Result::fail("Unknown factory instrument map.");
    int size=0;const auto* data=AcousticData::getNamedResource(resource,size);
    if(!data||size<1)return juce::Result::fail("Factory instrument recordings are missing.");
    juce::MemoryInputStream input(data,size_t(size),false);juce::ZipFile zip(input);
    const int mapIndex=zip.getIndexOfFileName((nylon?juce::String("Infinity_Nylon_Guitar"):name)+".sfz");if(mapIndex<0)return juce::Result::fail("Factory instrument map is missing.");
    std::unique_ptr<juce::InputStream> mapStream(zip.createStreamForEntry(mapIndex));if(!mapStream)return juce::Result::fail("Cannot read factory map.");
    auto result=infinity::samplemap::parse(mapStream->readEntireStreamAsString(),regions);if(result.failed())return result;
    std::map<juce::String,int> files;
    for(auto& region:regions){auto found=files.find(region.sample);
        if(found==files.end()){
            const int index=zip.getIndexOfFileName(region.sample);if(index<0)return juce::Result::fail("Factory guitar sample missing.");
            std::unique_ptr<juce::InputStream> stream(zip.createStreamForEntry(index));if(!stream)return juce::Result::fail("Cannot read factory guitar sample.");
            MappedAsset asset;auto bytes=std::make_shared<juce::MemoryBlock>();
            stream->readIntoMemoryBlock(*bytes);result=decodeSample(*bytes,asset.sample,true);if(result.failed())return result;
            asset.bytes=std::move(bytes);
            region.asset=int(assets.size());files[region.sample]=region.asset;assets.push_back(std::move(asset));
        }else region.asset=found->second;
        result=validateRegion(region,assets[size_t(region.asset)].sample.audio->getNumSamples());if(result.failed())return result;
    }
    return juce::Result::ok();
}
juce::Result SpaceInfinityProcessor::readSampleMap(const juce::File& file,std::vector<MappedAsset>& assets,std::vector<infinity::samplemap::Region>& regions){
    if(!file.existsAsFile()||file.getSize()>1024*1024)return juce::Result::fail("Choose a readable SFZ up to 1 MB.");
    auto result=infinity::samplemap::parse(file.loadFileAsString(),regions);if(result.failed())return result;
    for(size_t i=0;i<regions.size();++i)for(size_t j=0;j<i;++j){const auto& a=regions[i];const auto& b=regions[j];
        if(a.low<=b.high&&b.low<=a.high&&a.velLow<=b.velHigh&&b.velLow<=a.velHigh)
            return juce::Result::fail("Overlapping SFZ layers are not supported. Give each region a distinct key or velocity range.");
    }
    size_t total=0;std::map<juce::String,int> paths;
    for(auto& region:regions){
        if(region.release!=regions.front().release)return juce::Result::fail("SFZ maps currently require a shared amp release across regions.");
        const auto name=region.sample.unquoted().replaceCharacter('\\','/');
        if(juce::File::isAbsolutePath(name)||name.contains("..")||name.startsWithChar('*'))return juce::Result::fail("SFZ samples must use local relative paths inside the instrument folder.");
        const auto sampleFile=file.getParentDirectory().getChildFile(name);
        if(!sampleFile.hasFileExtension("wav"))return juce::Result::fail("This SFZ importer currently supports WAV samples.");
        const auto canonical=sampleFile.getFullPathName();auto found=paths.find(canonical);
        if(found==paths.end()){
            if(assets.size()>=128||sampleFile.getSize()<=0||sampleFile.getSize()>16*1024*1024
                ||(total+=size_t(sampleFile.getSize()))>mapByteLimit)return juce::Result::fail("SFZ instruments support up to 128 WAV files, 16 MB each and 64 MB total.");
            MappedAsset asset;auto bytes=std::make_shared<juce::MemoryBlock>();
            if(!sampleFile.loadFileAsData(*bytes))return juce::Result::fail("Cannot read SFZ sample: "+name);
            result=decodeSample(*bytes,asset.sample,true);if(result.failed())return juce::Result::fail(name+": "+result.getErrorMessage());
            asset.bytes=std::move(bytes);
            region.asset=int(assets.size());paths[canonical]=region.asset;assets.push_back(std::move(asset));
        }else region.asset=found->second;
        result=validateRegion(region,assets[size_t(region.asset)].sample.audio->getNumSamples());if(result.failed())return result;
    }
    return juce::Result::ok();
}
std::shared_ptr<const SpaceInfinityProcessor::SampleArchive> SpaceInfinityProcessor::makeSampleArchive(
    juce::MemoryBlock bytes,const std::vector<MappedAsset>& assets,
    const std::vector<infinity::samplemap::Region>& regions){
    if(bytes.isEmpty()&&regions.empty())return {};
    auto archive=std::make_shared<SampleArchive>();
    archive->wave=std::move(bytes);
    archive->regions=regions;
    archive->mappedWaves.reserve(assets.size());
    for(const auto& asset:assets)archive->mappedWaves.push_back(asset.bytes);
    return archive;
}
void SpaceInfinityProcessor::saveSampleMap(juce::XmlElement& xml,const SampleArchive& archive) {
    if(archive.regions.empty())return;
    auto* map=xml.createNewChildElement("SAMPLE_MAP");map->setAttribute("version",1);
    for(const auto& bytes:archive.mappedWaves)map->createNewChildElement("ASSET")->setAttribute("wav",bytes->toBase64Encoding());
    for(const auto& r:archive.regions){auto* row=map->createNewChildElement("REGION");
        row->setAttribute("asset",r.asset);row->setAttribute("low",r.low);row->setAttribute("high",r.high);row->setAttribute("velLow",r.velLow);row->setAttribute("velHigh",r.velHigh);row->setAttribute("root",r.root);
        row->setAttribute("offset",r.offset);row->setAttribute("end",r.end);row->setAttribute("loopStart",r.loopStart);row->setAttribute("loopEnd",r.loopEnd);row->setAttribute("loop",r.loop);
        row->setAttribute("tune",r.tune);row->setAttribute("volume",r.volume);row->setAttribute("pan",r.pan);
    }
}
juce::Result SpaceInfinityProcessor::restoreSampleMap(const juce::XmlElement& map,std::vector<MappedAsset>& assets,std::vector<infinity::samplemap::Region>& regions){
    if(map.getIntAttribute("version")!=1)return juce::Result::fail("Unsupported sample map version.");
    size_t total=0;
    for(auto* row:map.getChildIterator())if(row->hasTagName("ASSET")){
        MappedAsset asset;const auto encoded=row->getStringAttribute("wav");auto bytes=std::make_shared<juce::MemoryBlock>();
        if(assets.size()>=128||encoded.length()>23*1024*1024||!bytes->fromBase64Encoding(encoded)
            ||bytes->getSize()>16*1024*1024||(total+=bytes->getSize())>mapByteLimit)return juce::Result::fail("Invalid sample map audio.");
        const auto result=decodeSample(*bytes,asset.sample,true);if(result.failed())return result;
        asset.bytes=std::move(bytes);assets.push_back(std::move(asset));
    }
    for(auto* row:map.getChildIterator())if(row->hasTagName("REGION")){
        infinity::samplemap::Region r;r.asset=row->getIntAttribute("asset",-1);r.low=row->getIntAttribute("low");r.high=row->getIntAttribute("high",127);
        r.velLow=row->getIntAttribute("velLow",1);r.velHigh=row->getIntAttribute("velHigh",127);r.root=row->getIntAttribute("root",60);
        r.offset=row->getIntAttribute("offset");r.end=row->getIntAttribute("end",-1);r.loopStart=row->getIntAttribute("loopStart");r.loopEnd=row->getIntAttribute("loopEnd",-1);r.loop=row->getIntAttribute("loop");
        r.tune=row->getDoubleAttribute("tune");r.volume=row->getDoubleAttribute("volume");r.pan=row->getDoubleAttribute("pan");
        if(regions.size()>=256||r.asset<0||r.asset>=int(assets.size())||r.low<0||r.high>127||r.low>r.high||r.root<0||r.root>127
            ||r.velLow<0||r.velHigh>127||r.velLow>r.velHigh||r.loop<0||r.loop>2||r.offset<0
            ||!std::isfinite(r.tune)||std::abs(r.tune)>4800||!std::isfinite(r.volume)||r.volume < -96||r.volume>12||!std::isfinite(r.pan)||std::abs(r.pan)>100)
            return juce::Result::fail("Invalid sample map region.");
        auto result=validateRegion(r,assets[size_t(r.asset)].sample.audio->getNumSamples());if(result.failed())return result;regions.push_back(r);
    }
    return regions.empty()?juce::Result::fail("Empty sample map."):juce::Result::ok();
}
void SpaceInfinityProcessor::updateSampleVoice(Voice& voice){
    const auto& sample=audioSampleForSource(voice.source,voice.sampleZone);
    const bool mapped=userSample(voice.source)&&voice.sampleZone>=0;
    if(mapped){const auto& r=renderMedia->sample->regions[size_t(voice.sampleZone)];
        const int length=r.end-r.offset;
        voice.sampleStart=juce::jlimit(r.offset,r.end-1,r.offset+int(param("sampleStart")*length));
        voice.sampleEnd=juce::jlimit(voice.sampleStart+1,r.end,r.offset+int(param("sampleEnd")*length));
        voice.sampleLoopStart=juce::jlimit(voice.sampleStart,voice.sampleEnd-1,r.loopStart);
        voice.mappedLoopEnd=juce::jlimit(voice.sampleLoopStart+1,voice.sampleEnd,r.loopEnd);
        voice.sampleLoop=param("sampleLoop")>.5f&&r.loop!=0&&(r.loop!=2||!voice.released);
        const double root=r.root+60-param("sampleRoot");
        voice.sampleStep=sample.sampleRate/sr*std::exp2((voice.note-root+r.tune*.01)/12.)*(param("sampleReverse")>.5f?-1:1);
        voice.mappedGain=juce::Decibels::decibelsToGain(float(r.volume));voice.mappedPan=float(r.pan*.01);
    }else{
        const int last=sample.audio->getNumSamples()-1-(voice.sampleZone>=0&&voice.sampleLoopStart>0?int(sample.sampleRate*.1):0);if(last<2)return;
        voice.sampleStart=juce::jlimit(0,last-1,int(param("sampleStart")*last));voice.sampleEnd=juce::jlimit(voice.sampleStart+1,last,int(param("sampleEnd")*last));voice.sampleLoop=param("sampleLoop")>.5f;
        const int root=rootForSource(voice.source,voice.sampleZone,int(param("sampleRoot")));
        voice.sampleStep=sample.sampleRate/sr*std::exp2((voice.note-root)/12.0)*(param("sampleReverse")>.5f?-1:1);
        voice.mappedGain=1;voice.mappedPan=0;
    }
}

