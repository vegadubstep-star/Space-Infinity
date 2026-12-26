"""Exact full-rate specialization of the prior pinned/compact owned note path."""
from pathlib import Path
import re
root=Path("native-vst3")
def once(s,a,b):
    assert s.count(a)==1,(s.count(a),a[:200])
    return s.replace(a,b,1)
h=root/"Source/PluginProcessor.h"
s=h.read_text()
s=once(s,"    auto padPinnedCountsForTesting() const noexcept {return padPinnedCounts;}","    auto padPinnedCountsForTesting() const noexcept {return padPinnedCounts;}\n    void usePadSpecializedForTesting(bool on,bool blend) noexcept {diagnosticPadSpecialized=on;diagnosticPadPreblend=blend;padSpecialCounts={};padBlendAudit={};}\n    auto padSpecialCountsForTesting() const noexcept {return padSpecialCounts;}\n    auto padBlendAuditForTesting() const noexcept {return padBlendAudit;}")
s=once(s,"    std::array<uint64_t,4> padPinnedCounts{};","    bool diagnosticPadSpecialized=false,diagnosticPadPreblend=false;\n    std::array<uint64_t,8> padSpecialCounts{}; // tiles, full frames, prepared reads, accepted cached hits/misses, packed arms, accepted packed stacks, phase mismatch\n    std::array<double,3> padBlendAudit{};\n    std::array<uint64_t,4> padPinnedCounts{};")
h.write_text(s)
p=root/"Source/PluginProcessor.cpp"
s=p.read_text()
s=once(s,"    struct OwnedNote {","""    struct SpecialFrameRead {
        infinity::CustomTableQuality::FrameRead value{};
        float scan=0.f;
        bool valid=false;
        const float* packed=nullptr;
    };
    using SpecialFrameReads=std::array<SpecialFrameRead,2>;
    struct OwnedNote {""")
s=once(s,"        uint64_t kernelFrames=0,kernelTaps=0;","        uint64_t kernelFrames=0,kernelTaps=0;\n        uint64_t sharedReadHits=0,sharedReadMisses=0,packedStacks=0,packedPhaseMismatch=0;\n        std::array<double,3> blendAudit{};")
start=s.index("    const auto makeOwnedStep=[&]()")
end=s.index("    const auto makeOwnedPacketStep=",start)
body=s[start:end]
body=once(body,"const auto makeOwnedStep=[&]()","const auto makeOwnedStep=[&](auto specialization)")
a=body.index("return ["); b=body.index("](const NoteTileFrame",a)
cap=body[a:b]
# Value captures preserved for baseline; specialize only fields proved by dispatch.
fields={"declick":"true","unison1":"16","unison2":"16","sharedUnison":"true","manualUnison":"true","filterMode":"0","cleanVco":"true","useAvx2Saw":"true","diagnosticPadTables":"true"}
for k in fields:
    # Existing initializers have identical RHS, except simple value captures.
    cap,n=re.subn(r"(?<=, )"+k+r"(?:="+k+r")?(?=,)",k+"Value="+k,cap)
    assert n==1,(k,n)
cap=cap.replace("return [","return [specialization, ",1)
body=body[:a]+cap+body[b:]
key="OwnedNote& owned,NoteTileResult& result) noexcept {"
body=once(body,key,"OwnedNote& owned,NoteTileResult& result,const SpecialFrameReads* frameReads=nullptr) noexcept {\n        constexpr bool specialized=decltype(specialization)::value;\n"+"\n".join("        const auto "+k+"=specialized?"+v+":"+k+"Value;" for k,v in fields.items()))
body=once(body,"const bool memo=groupedLocalLfos&&voiceCount>=4;","const bool memo=!specialized&&groupedLocalLfos&&voiceCount>=4; // this owned call has exactly one note and a fresh invalid memo")
body=once(body,"const bool sparseEligible=nativeEdgeMix==0.f&&sparseEligibleBlock[oscIndex]&&","const bool sparseEligible=!specialized&&nativeEdgeMix==0.f&&sparseEligibleBlock[oscIndex]&&")
body=once(body,"if(sparseEligibleBlock[oscIndex]&&!sparseEligible)","if(!specialized&&sparseEligibleBlock[oscIndex]&&!sparseEligible)")
body=once(body,"int count,int shape,float width,float gain,float /*blend*/","int suppliedCount,int shape,float width,float gain,float /*blend*/")
body=once(body,"auto& phase=phaseBank.main();auto extras=phaseBank.extras();","const int count=specialized?16:suppliedCount;\n                auto& phase=phaseBank.main();auto extras=phaseBank.extras();")
# Only substitute geometry.total in the owned stack lambda, not other contexts.
i=body.index("const auto stack=[&]"); j=body.index("const float beforeA=raw",i)
stack=body[i:j]
stack=stack.replace("geometry.total","tapCount")
pat="const auto& geometry=stackGeometry[size_t(oscillator)];const auto& settings=unisonSettings[size_t(oscillator)];"
stack=once(stack,pat,pat+"\n                const int tapCount=specialized?16:geometry.total;")
stack=once(stack,"const auto f=shape==30?ownedQuality->frameRead(scan):physicalWaveBankForPadProbe().frameRead(shape,scan);","""infinity::CustomTableQuality::FrameRead f;
                    if(specialized&&frameReads!=nullptr){
                        const auto& selected=(*frameReads)[oscIndex];
                        if(selected.valid&&selected.scan==scan){
                            f=selected.value;
                            if(diagnosticCountPadTables)++owned.sharedReadHits;
                        }else{
                            f=shape==30?ownedQuality->frameRead(scan):physicalWaveBankForPadProbe().frameRead(shape,scan);
                            if(diagnosticCountPadTables)++owned.sharedReadMisses;
                        }
                    }else f=shape==30?ownedQuality->frameRead(scan):physicalWaveBankForPadProbe().frameRead(shape,scan);""")
# On an exactly held descriptor, packed first/slope is a deliberately
# reassociated arithmetic candidate, never the exact specialization.
original="""infinity::renderAdjacentTable16(phaseBank.data(),rates.data(),unisonRateRamps[oscIndex].logarithms.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),rate,baseLod,allTopMip,
                            band,stackLevel,width,raw,rawSide);"""
stack=once(stack,original,"""const float* packed=nullptr;
                        if(specialized&&frameReads!=nullptr){const auto& selected=(*frameReads)[oscIndex];if(selected.valid&&selected.scan==scan)packed=selected.packed;}
                        if(packed){
                            alignas(32) std::array<double,16> shadow;
                            float refMid=raw,refSide=rawSide;
                            if(diagnosticCountPadTables)std::copy_n(phaseBank.data(),16,shadow.data());
                            infinity::renderPackedSlope16(phaseBank.data(),rates.data(),unisonRateRamps[oscIndex].logarithms.data(),
                                geometry.weights.data(),geometry.stereoSpread.data(),rate,baseLod,allTopMip,
                                {packed,packed,0.f},stackLevel,width,raw,rawSide);
                            if(diagnosticCountPadTables){
                                const float initialMid=refMid,initialSide=refSide;
                                infinity::renderAdjacentTable16(shadow.data(),rates.data(),unisonRateRamps[oscIndex].logarithms.data(),
                                    geometry.weights.data(),geometry.stereoSpread.data(),rate,baseLod,allTopMip,
                                    band,stackLevel,width,refMid,refSide);
                                ++owned.packedStacks;
                                if(std::memcmp(shadow.data(),phaseBank.data(),16*sizeof(double)))++owned.packedPhaseMismatch;
                                const double em=double(raw)-refMid,es=double(rawSide)-refSide;
                                const double rm=double(refMid)-initialMid,rs=double(refSide)-initialSide;
                                owned.blendAudit[0]+=em*em+es*es;owned.blendAudit[1]+=rm*rm+rs*rs;
                                owned.blendAudit[2]=std::max({owned.blendAudit[2],std::abs(em),std::abs(es)});
                            }
                        }else """+original)
body=body[:i]+stack+body[j:]
# No FM/sub-FM in this specialized route. Other warps and all state retained.
body=once(body,"const float sourceA=warp2==4?","const float sourceA=specialized?0.f:warp2==4?")
body=once(body,"const float sourceB=warp1==4?","const float sourceB=specialized?0.f:warp1==4?")
s=s[:start]+body+s[end:]
# All reference uses retain the original non-specialized instantiation.
assert s.count("makeOwnedStep()")==3,s.count("makeOwnedStep()")
s=s.replace("makeOwnedStep()","makeOwnedStep(std::false_type{})")
s=once(s,"using OwnedStep=decltype(makeOwnedStep(std::false_type{}));","using OwnedStep=decltype(makeOwnedStep(std::false_type{}));\n    using SpecializedOwnedStep=decltype(makeOwnedStep(std::true_type{}));\n    static_assert(std::is_trivially_copyable_v<SpecializedOwnedStep>);")
s=once(s,"        candidate13StackFrames+=d.kernelFrames;candidate13TapFrames+=d.kernelTaps;","        padSpecialCounts[3]+=d.sharedReadHits;padSpecialCounts[4]+=d.sharedReadMisses;\n        padSpecialCounts[6]+=d.packedStacks;padSpecialCounts[7]+=d.packedPhaseMismatch;\n        padBlendAudit[0]+=d.blendAudit[0];padBlendAudit[1]+=d.blendAudit[1];padBlendAudit[2]=std::max(padBlendAudit[2],d.blendAudit[2]);\n        candidate13StackFrames+=d.kernelFrames;candidate13TapFrames+=d.kernelTaps;")
# Same compact shape and ownership. Read cache is immutable for workers.
i=s.index("    struct CompactWideTile {");j=s.index("    static_assert(sizeof(CompactWideTile)",i)
tile=s[i:j].replace("CompactWideTile","SpecializedWideTile").replace("OwnedStep","SpecializedOwnedStep")
tile=once(tile,"        std::array<std::optional<NoteTileFrame>,256> frames;","        std::array<std::optional<NoteTileFrame>,256> frames;\n        std::array<SpecialFrameReads,256> reads{};\n        alignas(32) std::array<std::array<float,9*512*2>,2> packed;")
tile=once(tile,"step(*frames[size_t(j)],owner,duplicate,duplicateOutput[size_t(j)]);","step(*frames[size_t(j)],owner,duplicate,duplicateOutput[size_t(j)],&reads[size_t(j)]);")
tile=once(tile,"step(*frames[size_t(j)],indices[k],d,output[k][size_t(j)]);","step(*frames[size_t(j)],indices[k],d,output[k][size_t(j)],&reads[size_t(j)]);")
s=s[:j]+tile+"    static_assert(sizeof(SpecializedWideTile)<=padwide0928::capacity&&alignof(SpecializedWideTile)<=64);\n"+s[j:]
# Prepare only shapes which the existing clean physical/custom optimized
# stack can select. Exact scan equality checked before use; all local scans
# and heterogeneous shapes remain original fallback. Cache not a new asset.
s=once(s,"            if(publish){\n                padWidePool->publish(*slot,voiceWork.count);","""            if constexpr(std::is_same_v<std::decay_t<decltype(tile)>,SpecializedWideTile>){
                const int shapes[2]={wave,secondWave};
                for(int j=0;j<n;++j){
                    const auto& f=*tile.frames[size_t(j)];
                    const auto& scanned=std::get<13>(f);
                    const auto& moving=std::get<9>(f);
                    const bool shared=std::get<49>(f);
                    const float a=shared?std::get<50>(f):juce::jlimit(0.f,1.f,juce::jlimit(0.f,1.f,scanned[0]+modulation[23])+moving[23]);
                    const float scans[2]={a,shared?std::get<51>(f):independentWTPos?scanned[1]:a};
                    for(size_t o=0;o<2;++o){
                        const int shape=shapes[o];
                        if((shape==30||(shape>=4&&shape<=9))&&std::isfinite(scans[o])){
                            auto& r=tile.reads[size_t(j)][o];r.scan=scans[o];
                            r.value=shape==30?renderTable.quality->frameRead(r.scan):physicalWaveBankForPadProbe().frameRead(shape,r.scan);
                            r.valid=true;
                            if(diagnosticCountPadTables)++padSpecialCounts[2];
                        }
                    }
                }
                if(diagnosticPadPreblend)for(size_t o=0;o<2;++o){
                    const auto& q=tile.reads[0][o];
                    bool held=q.valid&&q.value.blend!=0.f;
                    for(int j=1;j<n;++j){const auto& r=tile.reads[size_t(j)][o];held=held&&r.valid&&r.scan==q.scan&&r.value.first==q.value.first&&r.value.second==q.value.second&&r.value.blend==q.value.blend;}
                    if(held){
                        // Build once in bounded owned slot, not on stack or
                        // in a worker. All local motion and non-reuseLod
                        // routes retain full original reads.
                        auto& t=tile.packed[o];
                        for(int i=0;i<9*512;++i){const float a=q.value.first[i],b=q.value.second[i];t[size_t(2*i)]=a+(b-a)*q.value.blend;}
                        for(int i=0;i<9*512;++i){const int next=(i&~511)|((i+1)&511);t[size_t(2*i+1)]=t[size_t(2*next)]-t[size_t(2*i)];}
                        for(int j=0;j<n;++j)tile.reads[size_t(j)][o].packed=t.data();
                        if(diagnosticCountPadTables)++padSpecialCounts[5];
                    }
                }
            }
            if(publish){
                padWidePool->publish(*slot,voiceWork.count);""")
# All constant assumptions explicitly qualify at tile entry, including count.
# Same pre-existing geometry, note age, release/retirement and MIDI guards.
s=once(s,"            }else if(diagnosticPadCompactWindow&&n<=256){","""            }else if(diagnosticPadSpecialized&&diagnosticPadCompactWindow&&n<=256&&filterMode==0&&
                      cleanVco&&manualUnison&&declick&&sharedUnison&&useAvx2Saw&&diagnosticPadTables&&
                      unison1==16&&unison2==16&&stackGeometry[0].total==16&&stackGeometry[1].total==16&&
                      !sparseAny&&warp1!=1&&warp1!=4&&warp2!=1&&warp2!=4){
                auto& tile=slot->construct<SpecializedWideTile>(makeOwnedStep(std::true_type{}),n);
                pin();++padPinnedCounts[0];++padSpecialCounts[0];
                if(voiceWork.count==24){
                    size_t released=0;for(size_t k=0;k<voiceWork.count;++k)released+=voices[voiceWork.indices[k]].released;
                    if(released==16){padPinnedCounts[3]+=uint64_t(n);padSpecialCounts[1]+=uint64_t(n);}
                }
                renderWindow(tile);
            }else if(diagnosticPadCompactWindow&&n<=256){""")
p.write_text(s)
p=root/"Tests/PadStackQuick0928.h";s=p.read_text()
s=once(s,"if(mode!=255&&mode!=2303&&mode!=3327)","if(mode!=3327&&mode!=7423&&mode!=15615)")
s=once(s,"        p->usePadPinnedForTesting((mode&1024)!=0,(mode&2048)!=0);","        p->usePadPinnedForTesting(true,true);\n        p->usePadSpecializedForTesting((mode&4096)!=0,(mode&8192)!=0);")
s=once(s,"compact_full_frames\\n","compact_full_frames,special_tiles,special_full_frames,special_read_prepared,special_read_hits,special_read_misses,packed_arms,packed_stacks,packed_phase_mismatch,blend_error_power,blend_ref_power,blend_max_error\\n")
needle="for(auto x:p->padPinnedCountsForTesting())sum<<','<<x;"
s=once(s,needle,needle+"\n        for(auto x:p->padSpecialCountsForTesting())sum<<','<<x;\n        for(auto x:p->padBlendAuditForTesting())sum<<','<<x;")
p.write_text(s)

p=root/"Source/AdjacentTable16.h"
s=p.read_text()
s=once(s,"void renderAdjacentTable16(", "void renderPackedSlope16(double*,const double*,const double*,const float*,const float*,double,double,bool,const BuiltinFrameRead&,float,float,float&,float&) noexcept;\nvoid renderAdjacentTable16(")
p.write_text(s)
p=root/"CMakeLists.txt";s=p.read_text()
# Same AVX2 compile options as the original table kernel, same target.
s=s.replace("Source/AdjacentTable16.cpp Source/VectorWarp16.cpp","Source/AdjacentTable16.cpp Source/PadPackedSlope0928.cpp Source/VectorWarp16.cpp")
p.write_text(s)
