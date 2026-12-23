from pathlib import Path
import difflib
p=Path('PluginProcessor.temporal-draft.cpp');orig=p.read_text();s=orig
h=Path('../../candidate17/draft/native-vst3/Source/PluginProcessor.h').read_text();nh=h
guard='defined(INFINITY_C24_TEMPORAL_RESEARCH) && defined(INFINITY_C23_POSITIVE_PAIR_RESEARCH) && (defined(__x86_64__) || defined(_M_X64))'
# Layout is deliberately unconditional across plugin/test TUs.
nh=nh.replace('#include "VoiceState.h"','#include "VoiceState.h"\n#include "FrameTile24.h"\n#include <memory>')
a='    bool refinedSoundEnabled()const'
assert nh.count(a)==1
nh=nh.replace(a,'''    // Offline test only: set/reset and read after stopping rendering.
    // No APVTS ID, saved state, user quality switch or hidden tap reduction.
    void useCandidate24ForTesting(bool enabled) noexcept {
        candidate24Mode.store(enabled,std::memory_order_relaxed);
        candidate24Counters.fill(0);
    }
    // tiles, full tiles, captured frames, positive pair note frames,
    // full eight-frame pair note frames, fallback notes, retire stops,
    // immediate frames, peak actually sounding note count in a tile frame.
    std::array<uint64_t,9> candidate24CountsForTesting() const noexcept {return candidate24Counters;}
'''+a,1)
a='    std::atomic<int> candidate17Mode{0};'
assert nh.count(a)==1
nh=nh.replace(a,a+'''
    std::atomic<bool> candidate24Mode{false};
    std::array<uint64_t,9> candidate24Counters{};
    // Allocated in prepareToPlay only when C24 research is compiled.
    std::unique_ptr<infinity::tile24::Tile<infinity::tile23::PreparedPositivePair>> candidate24Tile;
''',1)
a='void SpaceInfinityProcessor::prepareToPlay(double sampleRate,int maxSamples){'
assert s.count(a)==1
s=s.replace(a,a+'''
#if '''+guard+'''
    if(!candidate24Tile)candidate24Tile=std::make_unique<infinity::tile24::Tile<infinity::tile23::PreparedPositivePair>>();
#endif
''',1)
# The reference uses fixed, already prepared callback-external storage.
# Avoid dereferencing on startup without prepareToPlay: fall back to stack
# storage only in malformed host path? Instead take a pointer and use only
# when mode enabled and prepared. Replace all uses with pointer and guard.
s=s.replace('infinity::tile24::Tile<TileNote> temporalTile;', '''auto* temporalTile=candidate24Tile.get();
    const bool temporalRequested=temporalTile!=nullptr&&candidate24Mode.load(std::memory_order_relaxed);''',1)
s=s.replace('temporalTile.', 'temporalTile->')
# Stage branches specialize at compile time; captures only used by the
# relevant continuation. Prevent duplicated setup on the replay path.
s=s.replace('const auto frameCore=[&](int s,const CapturedFrame& captured,TileStage stage,int k){','''const auto frameCore=[&](int s,const CapturedFrame& captured,auto stageTag,int k){
        constexpr TileStage stage=decltype(stageTag)::value;''')
s=s.replace('#include "FrameTile24.h"\n#endif','#include "FrameTile24.h"\n#include <type_traits>\n#endif',1)
s=s.replace('frameCore(s,frame,TileStage::immediate,0)','frameCore(s,frame,std::integral_constant<TileStage,TileStage::immediate>{},0)')
s=s.replace('frameCore(t,*tileFrames[size_t(count)],TileStage::prepare,count)','frameCore(t,*tileFrames[size_t(count)],std::integral_constant<TileStage,TileStage::prepare>{},count)')
s=s.replace('frameCore(s+k,*tileFrames[size_t(k)],TileStage::replay,k)','frameCore(s+k,*tileFrames[size_t(k)],std::integral_constant<TileStage,TileStage::replay>{},k)')
s=s.replace('if constexpr(!SynthOnly)return false;\n        if(s==0','if constexpr(!SynthOnly)return false;\n        if(!temporalRequested||s==0')
a='''        auto& v=voices[slot];
        infinity::tile23::renderPreparedPair(v,count,tileStackBank,notes,'''
assert s.count(a)==1
s=s.replace(a,'''        auto& v=voices[slot];
        candidate24Counters[3]+=uint64_t(count);
        if(count==8)candidate24Counters[4]+=8;
        infinity::tile23::renderPreparedPair(v,count,tileStackBank,notes,''',1)
a='''                temporalTile->flush(voiceSlot,k,renderTileRun);'''
assert s.count(a)==1
s=s.replace(a,'''                ++candidate24Counters[5];
'''+a,1)
a='''        if(!temporalEligible(s)){const auto frame=beginFrame(s);'''
assert s.count(a)==1
s=s.replace(a,'''        if(!temporalEligible(s)){if(temporalRequested)++candidate24Counters[7];const auto frame=beginFrame(s);''',1)
a='''        temporalTile->flushAll(count,renderTileRun);
        for(int k=0;k<count;++k)frameCore'''
assert s.count(a)==1
s=s.replace(a,'''        ++candidate24Counters[0];if(count==8)++candidate24Counters[1];
        candidate24Counters[2]+=uint64_t(count);if(temporalTile->stop)++candidate24Counters[6];
        for(int k=0;k<count;++k){
            uint64_t sounding=0;
            for(size_t slot=0;slot<voices.size();++slot){
                const auto work=temporalTile->work[slot][size_t(k)];
                sounding+=work==TileWork::pendingPair||work==TileWork::ready;
            }
            candidate24Counters[8]=std::max(candidate24Counters[8],sounding);
        }
        temporalTile->flushAll(count,renderTileRun);
        for(int k=0;k<count;++k)frameCore''',1)
p=Path('PluginProcessor.temporal-hook-draft.cpp');p.write_text(s)
# Patch both source/header in native tree.
def diff(a,b,name):return ''.join(difflib.unified_diff(a.splitlines(keepends=True),b.splitlines(keepends=True),fromfile='a/native-vst3/Source/'+name,tofile='b/native-vst3/Source/'+name))
Path('runtime-hook-draft.patch').write_text(diff(orig,s,'PluginProcessor.cpp')+diff(h,nh,'PluginProcessor.h'))
# CMake diagnostics. Source C23 option already adds ISA-specific objects.
cm=Path('../../candidate23/packet/patch-check/native-vst3/CMakeLists.txt').read_text()
a='if(INFINITY_C23_POSITIVE_PAIR_RESEARCH)'
assert cm.count(a)==1
ncm=cm.replace(a,'''option(INFINITY_C24_TEMPORAL_RESEARCH "Build guarded C24 temporal diagnostic (runtime default OFF)" OFF)
if(INFINITY_C24_TEMPORAL_RESEARCH AND NOT INFINITY_C23_POSITIVE_PAIR_RESEARCH)
    message(FATAL_ERROR "C24 needs the existing C23 positive-pair kernels")
endif()
if(INFINITY_C24_TEMPORAL_RESEARCH)
    target_compile_definitions(SpaceInfinity PRIVATE INFINITY_C24_TEMPORAL_RESEARCH=1)
endif()
'''+a,1)
Path('cmake-temporal-draft.patch').write_text(''.join(difflib.unified_diff(cm.splitlines(keepends=True),ncm.splitlines(keepends=True),fromfile='a/native-vst3/CMakeLists.txt',tofile='b/native-vst3/CMakeLists.txt')))
