"""CI-only callback-window owned note jobs and separate wake attribution.
Requires exact prior owned injection. Retains mode63 and all ordinary DSP.
Large tiles are deliberately a source packet/age boundary for future selective
source islands, but this revision does not change sample rate or signal.
"""
from pathlib import Path
root=Path('native-vst3')
def replace(name,a,b):
    p=root/name;s=p.read_text();assert s.count(a)==1,(name,a,s.count(a));p.write_text(s.replace(a,b))
replace('Source/PluginProcessor.h','#include "PadOwnedPool0928.h"','#include "PadOwnedPool0928.h"\n#include "PadWidePool0928.h"')
replace('Source/PluginProcessor.h','    std::unique_ptr<padowned0928::Pool> padOwnedPool;', '''    std::unique_ptr<padowned0928::Pool> padOwnedPool;
    std::unique_ptr<padwide0928::Pool> padWidePool;
    std::unique_ptr<padwide0928::Pool::Slot> padWideCallerScratch;
    bool diagnosticPadWide=false,diagnosticPadWake=false;
    std::array<uint64_t,7> padWideCounts{};''')
replace('Source/PluginProcessor.h','    void finishPadOwnedForTesting() noexcept {if(padOwnedPool)padOwnedPool->stop();}', '''    void usePadWideForTesting(bool wide,bool wake) noexcept {diagnosticPadWide=wide;diagnosticPadWake=wake;padWideCounts={};}
    void finishPadOwnedForTesting() noexcept {if(padOwnedPool)padOwnedPool->stop();if(padWidePool)padWidePool->stop();}
    auto padWideCountsForTesting() const noexcept {return padWideCounts;}
    auto padWakeCountsForTesting() const noexcept {return padWidePool?padWidePool->wakeStats():std::array<uint64_t,4>{};}''')
replace('Source/PluginProcessor.h','return padOwnedPool?padOwnedPool->threadCount():0u;', 'return padWidePool?padWidePool->threadCount():padOwnedPool?padOwnedPool->threadCount():0u;')
replace('Source/PluginProcessor.h','return padOwnedPool?padOwnedPool->workerStats():std::array<uint64_t,5>{};','return padWidePool?padWidePool->workerStats():padOwnedPool?padOwnedPool->workerStats():std::array<uint64_t,5>{};')
replace('Source/PluginProcessor.cpp','''    padOwnedPool.reset();
    if(diagnosticPadWorkers){
        const unsigned cores=std::thread::hardware_concurrency();
        padOwnedPool=std::make_unique<padowned0928::Pool>(cores>1?std::min(5u,cores-1):0u,diagnosticPadWorkerProbe);
    }''','''    padOwnedPool.reset();padWidePool.reset();padWideCallerScratch.reset();
    if(diagnosticPadWorkers){
        const unsigned cores=std::thread::hardware_concurrency();
        const unsigned workers=cores>1?std::min(5u,cores-1):0u;
        if(diagnosticPadWide){
            padWideCallerScratch=std::make_unique<padwide0928::Pool::Slot>();
            padWidePool=std::make_unique<padwide0928::Pool>(workers,diagnosticPadWorkerProbe,diagnosticPadWake);
        }else padOwnedPool=std::make_unique<padowned0928::Pool>(workers,diagnosticPadWorkerProbe);
    }''')
# Original 64-frame mode retains storage and commit order. Wide mode uses
# separate per-note output arrays, with exactly one copied tape in owned slot.
replace('Source/PluginProcessor.cpp','const int n,auto& results','const int n,auto& results') if False else None
replace('Source/PluginProcessor.cpp','const auto commitOwned=[&](const OwnedNote& d,size_t slot,int n,auto& results) noexcept {','const auto commitOwned=[&](const OwnedNote& d,size_t slot,int n,auto& results,const auto& outputTape) noexcept {')
replace('Source/PluginProcessor.cpp','for(int j=0;j<n;++j){results[size_t(j)][slot]=d.result[size_t(j)];if(!d.result[size_t(j)].written)++diagnosticPadNoteTileCounts[5];}', 'for(int j=0;j<n;++j){results[size_t(j)][slot]=outputTape[size_t(j)];if(!outputTape[size_t(j)].written)++diagnosticPadNoteTileCounts[5];}')
replace('Source/PluginProcessor.cpp','commitOwned(tile.notes[k],slot,n,results);','commitOwned(tile.notes[k],slot,n,results,tile.notes[k].result);')
replace('Source/PluginProcessor.cpp','commitOwned(duplicate,slot,n,results);','commitOwned(duplicate,slot,n,results,duplicate.result);')
replace('Source/PluginProcessor.cpp','commitOwned(d,slot,n,results);','commitOwned(d,slot,n,results,d.result);')
replace('Source/PluginProcessor.cpp','    const auto noteTileLength=[&](int s){','''    constexpr int wideCapacity=int(padwide0928::frameCapacity);
    struct WideTile {
        const OwnedStep step;
        // Control packets written once directly in the owned publication.
        // No processor or caller-stack reference, no second tape copy.
        std::array<std::optional<NoteTileFrame>,wideCapacity> frames;
        std::array<OwnedNote,24> notes{};
        std::array<size_t,24> indices{};
        std::array<std::array<NoteTileResult,wideCapacity>,24> output{};
        std::array<std::array<NoteTileResult,24>,wideCapacity> ordered{};
        OwnedNote duplicate{};
        std::array<NoteTileResult,wideCapacity> duplicateOutput{};
        const int length;
        WideTile(const OwnedStep& source,int n) noexcept:step(source),length(n){}
        void execute(size_t k,const padowned0928::Status* status) noexcept {
            auto& d=notes[k];
            for(int j=0;j<length;++j){
                if(status&&status->load(std::memory_order_acquire)!=padowned0928::running)return;
                step(*frames[size_t(j)],indices[k],d,output[k][size_t(j)]);
            }
            d.complete=true;
        }
    };
    static_assert(sizeof(WideTile)<=padwide0928::capacity&&alignof(WideTile)<=64);
    const auto noteTileLength=[&](int s,int capacity=noteTileCapacity){''')
# A lambda default argument cannot reference a local automatic variable; the
# original capacity is literal 64 and we pass wideCapacity explicitly.
replace('Source/PluginProcessor.cpp','int s,int capacity=noteTileCapacity','int s,int capacity=64')
replace('Source/PluginProcessor.cpp','const int len=std::min(noteTileCapacity,end-s);','const int len=std::min(capacity,end-s);')
replace('Source/PluginProcessor.cpp','''        if(const int n=noteTileLength(s);n>0){''','''        const bool wideEligible=diagnosticPadWide&&padWidePool&&padWideCallerScratch&&
            wave>=0&&wave<=51&&secondWave>=0&&secondWave<=51&&wave!=30&&secondWave!=30&&filterMode>=0&&filterMode<7;
        if(const int n=wideEligible?noteTileLength(s,wideCapacity):0;n>=128){
            for(size_t k=0;k<padframe0928::notes;++k)padFrameBank.release(k,voices[k]);
            const auto step=makeOwnedStep();
            auto* slot=padWidePool->acquire();
            const bool publish=slot!=nullptr;
            if(!publish){slot=padWideCallerScratch.get();++padOwnedCounts[6];++padWideCounts[4];}
            auto& tile=slot->construct<WideTile>(step,n);
            size_t released=0;
            for(size_t k=0;k<voiceWork.count;++k){
                tile.indices[k]=voiceWork.indices[k];
                released+=voices[tile.indices[k]].released;
                initOwned(tile.notes[k],tile.indices[k]);
            }
            for(int j=0;j<n;++j)tile.frames[size_t(j)].emplace(prepareNoteTileFrame(s+j));
            if(publish){
                padWidePool->publish(*slot,voiceWork.count);
                ++padWideCounts[5];
                for(size_t k=0;k<voiceWork.count;++k)if(slot->claim(k)){
                    tile.execute(k,nullptr);slot->finish(k);++padOwnedCounts[3];
                }
                for(size_t k=0;k<voiceWork.count;++k){
                    const size_t owner=tile.indices[k];
                    if(slot->completeOrCancel(k)){
                        commitOwned(tile.notes[k],owner,n,tile.ordered,tile.output[k]);++padOwnedCounts[4];
                    }else{
                        auto& d=tile.duplicate;initOwned(d,owner);
                        // Never read a speculative result after cancellation.
                        // Repeat the complete chronological job from canonical state.
                        for(int j=0;j<n;++j){tile.duplicateOutput[size_t(j)]=NoteTileResult{};step(*tile.frames[size_t(j)],owner,d,tile.duplicateOutput[size_t(j)]);}
                        d.complete=true;commitOwned(d,owner,n,tile.ordered,tile.duplicateOutput);++padOwnedCounts[5];
                    }
                }
            }else{
                for(size_t k=0;k<voiceWork.count;++k){
                    tile.execute(k,nullptr);
                    commitOwned(tile.notes[k],tile.indices[k],n,tile.ordered,tile.output[k]);
                }
            }
            for(int j=0;j<n;++j)finishNoteTileFrame(s+j,*tile.frames[size_t(j)],tile.ordered[size_t(j)]);
            ++padOwnedCounts[0];padOwnedCounts[1]+=uint64_t(n)*voiceWork.count;
            ++padWideCounts[0];padWideCounts[1]+=uint64_t(n);
            padWideCounts[3]=std::max(padWideCounts[3],uint64_t(n));padWideCounts[6]=sizeof(WideTile);
            if(voiceWork.count==24&&released==16){padOwnedCounts[2]+=uint64_t(n);padWideCounts[2]+=uint64_t(n);}
            if(diagnosticCountPadTables){
                ++diagnosticPadNoteTileCounts[0];diagnosticPadNoteTileCounts[1]+=uint64_t(n);
                diagnosticPadNoteTileCounts[2]+=uint64_t(n)*voiceWork.count;
                if(voiceWork.count==24&&released==16)diagnosticPadNoteTileCounts[3]+=uint64_t(n);
            }
            s+=n-1;continue;
        }
        if(const int n=noteTileLength(s);n>0){''')
replace('Tests/PadStackQuick0928.h','if(mode!=15&&mode!=31&&mode!=63)throw std::runtime_error("pad owned mode");','if(mode!=63&&mode!=127&&mode!=255)throw std::runtime_error("pad wide mode");')
replace('Tests/PadStackQuick0928.h','        p->usePadNoteTilesForTesting((mode&8)!=0);','        p->usePadNoteTilesForTesting((mode&8)!=0);\n        p->usePadWideForTesting((mode&64)!=0,(mode&128)!=0);')
replace('Tests/PadStackQuick0928.h','worker_threads\\n','worker_threads,wide_tiles,wide_frames,wide_full_frames,wide_max_length,wide_exhausted,wide_published,wide_payload_bytes,signals,worker_waits,wait_non_success,worker_cpu_100ns\\n')
replace('Tests/PadStackQuick0928.h',"<<p->padWorkerThreadsForTesting()<<'\\n';","<<p->padWorkerThreadsForTesting();\n        for(auto x:p->padWideCountsForTesting())sum<<','<<x;for(auto x:p->padWakeCountsForTesting())sum<<','<<x;sum<<'\\n';")
replace('CMakeLists.txt','target_sources(SpaceInfinity PRIVATE Source/GateShapes.cpp','target_sources(SpaceInfinity PRIVATE Source/PadWidePlatform0928.cpp Source/GateShapes.cpp')
print('Injected wide immutable callback-window tape; exact prior owned fallback; native tests required')
