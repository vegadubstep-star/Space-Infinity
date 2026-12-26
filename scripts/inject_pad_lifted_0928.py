"""Scoped 4x time-axis stage lift, after exact specialized injection."""
from pathlib import Path
root=Path("native-vst3")
def once(s,a,b):
    assert s.count(a)==1,(s.count(a),a[:150])
    return s.replace(a,b,1)
h=root/"Source/PluginProcessor.h";s=h.read_text()
s=once(s,"    auto padSpecialCountsForTesting() const noexcept {return padSpecialCounts;}", """    auto padSpecialCountsForTesting() const noexcept {return padSpecialCounts;}
    void usePadLiftedForTesting(bool on) noexcept {diagnosticPadLifted=on;padLiftedCounts={};}
    auto padLiftedCountsForTesting() const noexcept {return padLiftedCounts;}""")
s=once(s,"    bool diagnosticPadSpecialized=false,diagnosticPadPreblend=false;","    bool diagnosticPadLifted=false;\n    std::array<uint64_t,4> padLiftedCounts{}; // tiles, complete accepted notes, ages, exact fallback restarts\n    bool diagnosticPadSpecialized=false,diagnosticPadPreblend=false;")
h.write_text(s)
p=root/"Source/PluginProcessor.cpp";s=p.read_text()
s=once(s,'#include "PadFrameBank0928.h"','#include "PadFrameBank0928.h"\n#if defined(__x86_64__) || defined(_M_X64)\n#include "PadLiftedStage0928.h"\n#endif')
s=once(s,"        uint64_t sharedReadHits=0,sharedReadMisses=0,packedStacks=0,packedPhaseMismatch=0;","        uint64_t liftedNotes=0,liftedAges=0,liftedRestarts=0;\n        uint64_t sharedReadHits=0,sharedReadMisses=0,packedStacks=0,packedPhaseMismatch=0;")
a=s.index("    const auto makeOwnedStep=");b=s.index("    struct OwnedAgePacket",a)
body=s[a:b]
body=once(body,"const SpecialFrameReads* frameReads=nullptr) noexcept {","const SpecialFrameReads* frameReads=nullptr,padlift0928::Age* liftedAge=nullptr) noexcept {")
# The actual source and full per-voice control law remain verbatim. Stop at
# the first pre-filter state access, after original noise and A/B mix.
key="            if(voiceSignature>0)v.signature.preFilter(raw,rawSide,voiceSignature,signatureCoefficients);"
body=once(body,key,"""            if(liftedAge){
                // Save the current age, NOT the final note envelope.
                const float level=(1-ampVelocity+ampVelocity*v.velocity)*v.env*0.14f*labLevel*((upgraded?1+v.calibration.gain*character*.025f:1)+v.calibration.gain*detail[4]*voiceLevelScale);
                float centreWeight=0.f;
                if(voiced){centreWeight=1-std::max({voiceGain1>1.e-8f?std::abs(pan[0]):0.f,voiceGain2>1.e-8f?std::abs(pan[1]):0.f,voiceSubLevel>1.e-8f?std::abs(pan[2]):0.f,voiceNoise>1.e-8f?std::abs(pan[3]):0.f});}
                *liftedAge={raw,rawSide,rawSub,bypass,bypassSide,foundation,
                    voiceFc,voiceOnePole,voiceRes,movingModulation[5],level,centreWeight,true};
                return;
            }
"""+key)
s=s[:a]+body+s[b:]
s=once(s,"        padSpecialCounts[3]+=d.sharedReadHits;","        padLiftedCounts[1]+=d.liftedNotes;padLiftedCounts[2]+=d.liftedAges;padLiftedCounts[3]+=d.liftedRestarts;\n        padSpecialCounts[3]+=d.sharedReadHits;")
a=s.index("    struct SpecializedWideTile {");b=s.index("    static_assert(sizeof(SpecializedWideTile)",a)
tile=s[a:b]
# Preserve the original specialized baseline layout and implementation.
# Stage scratch is only present in the derived lifted candidate.
tile+= """    struct LiftedWideTile : SpecializedWideTile {
        const infinity::SignatureCoefficients signature;
        const infinity::SecondaryFilterSettings secondary;
        const bool stereo,voiced,match,refined,studioFlow;
        const double dc;
        const float drive;
        padlift0928::Controls stageControls;
        std::array<padlift0928::NoteScratch,24> stageScratch;
        padlift0928::NoteScratch duplicateStageScratch;
        LiftedWideTile(const SpecializedOwnedStep& source,int n,
            const infinity::SignatureCoefficients& c,const infinity::SecondaryFilterSettings& f,
            bool st,bool vc,bool mt,bool rf,bool sf,double dcCoef,float dr) noexcept:
            SpecializedWideTile(source,n),signature(c),secondary(f),stereo(st),voiced(vc),match(mt),refined(rf),studioFlow(sf),dc(dcCoef),drive(dr){}
        void renderNote(OwnedNote& d,size_t owner,std::array<NoteTileResult,256>& dest,
                        padlift0928::NoteScratch& scratch,const padowned0928::Status* status) noexcept {
            const auto running=[&](){return !status||status->load(std::memory_order_acquire)==padowned0928::running;};
            // Keep canonical private copy for an unexpected early retire.
            // A cancelled worker exits without any canonical commit.
            const OwnedNote initial=d;
            bool qualified=true;
            for(int j=0;j<length;++j){
                if(!running())return;
                scratch.age[size_t(j)].ready=false;
                step(*frames[size_t(j)],owner,d,dest[size_t(j)],&reads[size_t(j)],&scratch.age[size_t(j)]);
                if(!scratch.age[size_t(j)].ready){qualified=false;break;}
            }
            if(qualified){
                if(!running())return;
                if(!padlift0928::render(frames,length,stageControls,scratch,d.voice,d.post,dest,
                    signature,secondary,stereo,voiced,match,refined,studioFlow,dc,drive,running))return;
                ++d.liftedNotes;d.liftedAges+=uint64_t(length);d.complete=true;return;
            }
            d=initial;
            for(int j=0;j<length;++j)dest[size_t(j)]=NoteTileResult{};
            ++d.liftedRestarts;
            for(int j=0;j<length;++j){
                if(!running())return;
                step(*frames[size_t(j)],owner,d,dest[size_t(j)],&reads[size_t(j)]);
            }
            d.complete=true;
        }
        void renderDuplicate(size_t owner) noexcept {
            for(int j=0;j<length;++j)duplicateOutput[size_t(j)]=NoteTileResult{};
            renderNote(duplicate,owner,duplicateOutput,duplicateStageScratch,nullptr);
        }
        void execute(size_t k,const padowned0928::Status* status) noexcept {
            renderNote(notes[k],indices[k],output[k],stageScratch[k],status);
        }
    };
    static_assert(sizeof(LiftedWideTile)<=padwide0928::capacity&&alignof(LiftedWideTile)<=64);
"""
s=s[:a]+tile+s[b:]
s=once(s,"            if constexpr(std::is_same_v<std::decay_t<decltype(tile)>,SpecializedWideTile>){","""            if constexpr(std::is_same_v<std::decay_t<decltype(tile)>,LiftedWideTile>)
                tile.stageControls.prepare(tile.frames,n,tile.refined);
            if constexpr(std::is_base_of_v<SpecializedWideTile,std::decay_t<decltype(tile)>>){""")
key="""                auto& tile=slot->construct<SpecializedWideTile>(makeOwnedStep(std::true_type{}),n);
                pin();++padPinnedCounts[0];++padSpecialCounts[0];if(sparseAny)++padSpecialCounts[8];
                if(voiceWork.count==24){
                    size_t released=0;for(size_t k=0;k<voiceWork.count;++k)released+=voices[voiceWork.indices[k]].released;
                    if(released==16){padPinnedCounts[3]+=uint64_t(n);padSpecialCounts[1]+=uint64_t(n);}
                }
                renderWindow(tile);"""
s=once(s,key,"""                auto launchSpecial=[&](auto& tile){
                    pin();++padPinnedCounts[0];++padSpecialCounts[0];if(sparseAny)++padSpecialCounts[8];
                    if(voiceWork.count==24){
                        size_t released=0;for(size_t k=0;k<voiceWork.count;++k)released+=voices[voiceWork.indices[k]].released;
                        if(released==16){padPinnedCounts[3]+=uint64_t(n);padSpecialCounts[1]+=uint64_t(n);}
                    }
                    renderWindow(tile);
                };
                if(diagnosticPadLifted){
                    auto& tile=slot->construct<LiftedWideTile>(makeOwnedStep(std::true_type{}),n,
                        signatureCoefficients,secondary,stereoFilters,voiced,matchFilter,refined,studioFlow,dcCoefficient,drive);
                    ++padLiftedCounts[0];launchSpecial(tile);
                }else{
                    auto& tile=slot->construct<SpecializedWideTile>(makeOwnedStep(std::true_type{}),n);
                    launchSpecial(tile);
                }""")
p.write_text(s)
p=root/"Tests/PadStackQuick0928.h";s=p.read_text()
s=once(s,"if(mode!=3327&&mode!=7423&&mode!=15615)","if(mode!=3327&&mode!=7423&&mode!=15615&&mode!=23807)")
s=once(s,"        p->usePadSpecializedForTesting((mode&4096)!=0,(mode&8192)!=0);","        p->usePadSpecializedForTesting((mode&4096)!=0,(mode&8192)!=0);\n        p->usePadLiftedForTesting((mode&16384)!=0);")
s=once(s,"blend_max_error\\n","blend_max_error,lifted_tiles,lifted_notes,lifted_ages,lifted_restarts\\n")
s=once(s,"        for(auto x:p->padBlendAuditForTesting())sum<<','<<x;","        for(auto x:p->padBlendAuditForTesting())sum<<','<<x;\n        for(auto x:p->padLiftedCountsForTesting())sum<<','<<x;")
p.write_text(s)
p=root/"CMakeLists.txt";s=p.read_text()
# Same diagnostic source and x86 AVX2 compile policy as the prior isolated TU.
assert s.count("Source/PadPackedSlope0928.cpp Source/VectorWarp16.cpp")==3
s=s.replace("Source/PadPackedSlope0928.cpp Source/VectorWarp16.cpp","Source/PadPackedSlope0928.cpp Source/PadLiftedStage0928.cpp Source/VectorWarp16.cpp")
s+="""
# Research-only extracted stage proof, compiled on the same native toolchain.
add_executable(SpaceInfinityPadLiftedStage0928 Tests/PadLiftedStageTest0928.cpp Source/PadLiftedStage0928.cpp)
target_include_directories(SpaceInfinityPadLiftedStage0928 PRIVATE Source)
target_compile_features(SpaceInfinityPadLiftedStage0928 PRIVATE cxx_std_17)
if(MSVC)
  target_compile_options(SpaceInfinityPadLiftedStage0928 PRIVATE /fp:precise)
else()
  target_compile_options(SpaceInfinityPadLiftedStage0928 PRIVATE -ffp-contract=off)
  set_property(SOURCE Source/PadLiftedStage0928.cpp APPEND PROPERTY COMPILE_OPTIONS "-mavx2")
endif()
"""
p.write_text(s)
