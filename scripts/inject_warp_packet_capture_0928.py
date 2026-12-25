"""CI-only bounded actual source input capture, after X injections. No DSP changes."""
from pathlib import Path
root=Path('native-vst3/Source')
def edit(name,old,new):
 p=root/name;s=p.read_text();assert s.count(old)==1,(name,old,s.count(old));p.write_text(s.replace(old,new))
edit('AggregateBank.h','#include "AggregateStorage.h"','#include "AggregateStorage.h"\n#include <memory>')
edit('AggregateBank.h','    void report(int scenario) const noexcept;', '''    // Explicit QA-only capture, allocated during prepare, never in render.
    // Native Windows x64 little-endian format: 592-byte fixed records.
    struct CaptureRecord {
        uint64_t frame,age,sourceN;
        uint32_t slot,osc,mode,window;
        double rate,detune,ratios[16],spreads[16],before[16],after[16];
        float amount,previous,gain,width,mid,side;
    };
    static_assert(sizeof(CaptureRecord)==592);
    static constexpr size_t captureCapacity=4*256*slots*2;
    std::unique_ptr<CaptureRecord[]> capture;
    size_t captureUsed=0;
    uint32_t captureBlock=0;
    const char* captureFolder=nullptr;
    void report(int scenario) const noexcept;''')
edit('AggregateBank.cpp','    enabled=active;candidate=useCandidate;count=countRoutes;frame=0;', '''    enabled=active;candidate=useCandidate;count=countRoutes;frame=0;
    captureFolder=std::getenv("INFINITY_QA_PACKET_CAPTURE");captureUsed=0;captureBlock=0;capture.reset();
    if(captureFolder){
        if(!(active&&useCandidate&&countRoutes))fail("capture requires actual candidate count route");
        captureBlock=std::getenv("INFINITY_CLEAN_WARP_HOST96")?256u:128u;
        capture=std::make_unique<CaptureRecord[]>(captureCapacity);
    }''')
edit('AggregateBank.cpp','    s.lastFrame=frame;const auto n=s.n++;', '''    s.lastFrame=frame;const auto n=s.n++;
    CaptureRecord* captured=nullptr;
    if(capture){
        const uint64_t callback=(frame-1)/captureBlock;
        constexpr uint64_t windows[]{200,230,700,1000};
        for(uint32_t w=0;w<4;++w)if(callback==windows[w]){
            if(captureUsed>=captureCapacity)fail("bounded packet capture exceeded");
            captured=&capture[captureUsed++];
            captured->frame=frame;captured->age=age;captured->sourceN=uint64_t(n);
            captured->slot=uint32_t(slot);captured->osc=uint32_t(osc);captured->mode=uint32_t(mode);captured->window=w;
            captured->rate=rate;captured->detune=detune;captured->amount=amount;captured->previous=s.previous;
            captured->gain=gain;captured->width=width;
            std::copy_n(ratios,16,captured->ratios);std::copy_n(spreads,16,captured->spreads);std::copy_n(ph,16,captured->before);
            break;
        }
    }''')
edit('AggregateBank.cpp','    s.previous=amount;\n    if(count)++calls[size_t(osc)];','''    if(captured){std::copy_n(ph,16,captured->after);captured->mid=a;captured->side=b;}
    s.previous=amount;
    if(count)++calls[size_t(osc)];''')
edit('AggregateBank.cpp','    if(!enabled)return;\n    std::printf("QA_AGGREGATE_MODE,','''    if(!enabled)return;
    if(capture){
        char path[2048];
        int len=std::snprintf(path,sizeof(path),"%s/source-packets-%d.bin",captureFolder,sc);
        if(len<0||size_t(len)>=sizeof(path))fail("capture path");
        auto* file=std::fopen(path,"wb");if(!file)fail("capture open");
        const char magic[8]={'S','I','P','K','0','0','0','1'};
        const uint64_t count64=uint64_t(captureUsed);const uint32_t size32=sizeof(CaptureRecord);
        if(std::fwrite(magic,1,8,file)!=8||std::fwrite(&count64,8,1,file)!=1||
           std::fwrite(&captureBlock,4,1,file)!=1||std::fwrite(&size32,4,1,file)!=1)fail("capture header write");
        for(const auto& g:geometry)if(std::fwrite(g.weight.data(),4,16,file)!=16||std::fwrite(g.stereo.data(),4,16,file)!=16)fail("capture geometry write");
        if(std::fwrite(capture.get(),sizeof(CaptureRecord),captureUsed,file)!=captureUsed||std::fclose(file)!=0)fail("capture records write");
        std::printf("QA_SOURCE_PACKET_CAPTURE,%d,%u,%llu,%u\\n",sc,captureBlock,static_cast<unsigned long long>(captureUsed),size32);
    }
    std::printf("QA_AGGREGATE_MODE,''')
print('Packet capture applied; no callback I/O or new numerical route.')
