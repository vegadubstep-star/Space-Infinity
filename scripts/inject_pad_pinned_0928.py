"""CI-only exact 4x compact owned tile, ordered accumulation and pinned media.
No lower-rate source. Original mode255 remains reference; custom support only
when the current immutable mailbox snapshot can be pinned for the entire job.
"""
from pathlib import Path
root=Path('native-vst3')
def edit(name, replacements):
 p=root/name;s=p.read_text()
 for a,b in replacements:
  assert s.count(a)==1,(name,a[:160],s.count(a));s=s.replace(a,b)
 p.write_text(s)
h='Source/PluginProcessor.h';cpp='Source/PluginProcessor.cpp';pool='Source/PadWidePool0928.h';test='Tests/PadStackQuick0928.h'
edit(h,[
 ('    void usePadWideForTesting(bool wide,bool wake) noexcept','    void usePadPinnedForTesting(bool media,bool compact) noexcept {diagnosticPadPinned=media;diagnosticPadCompactWindow=compact;padPinnedCounts={};}\n    auto padPinnedCountsForTesting() const noexcept {return padPinnedCounts;}\n    void usePadWideForTesting(bool wide,bool wake) noexcept'),
 ('    std::unique_ptr<padwide0928::Pool> padWidePool;\n    std::unique_ptr<padwide0928::Pool::Slot> padWideCallerScratch;\n',''),
 ('    std::array<uint64_t,8> padPacketCounts{};','    bool diagnosticPadPinned=false,diagnosticPadCompactWindow=false;\n    std::array<uint64_t,4> padPinnedCounts{}; // compact, custom, pinned, compact full frames\n    std::array<uint64_t,8> padPacketCounts{};'),
 ('    const MediaRenderState* renderMedia=nullptr; // Audio thread exclusively.','''#if defined(__x86_64__) || defined(_M_X64)
    // Reverse member destruction order: join workers/release pins before
    // the mailbox and its immutable payloads are destroyed.
    std::unique_ptr<padwide0928::Pool> padWidePool;
    std::unique_ptr<padwide0928::Pool::Slot> padWideCallerScratch;
#endif
    const MediaRenderState* renderMedia=nullptr; // Audio thread exclusively.''')])
edit(pool,[
 ('        unsigned mxcsr=0;', '''        std::atomic<unsigned>* mediaPin=nullptr;
        void releaseMedia() noexcept {
            if(mediaPin){mediaPin->fetch_sub(1,std::memory_order_release);mediaPin=nullptr;}
        }
        // Caller only, before publishing ready jobs. Construct has released
        // previous pin only after acquire() established reusable.
        void holdMedia(std::atomic<unsigned>* p) noexcept {assert(!mediaPin);mediaPin=p;}
        ~Slot(){releaseMedia();}
        unsigned mxcsr=0;'''),
 ('            for(auto& s:state)s.store(idle,std::memory_order_relaxed);\n            auto* p=::new', '            assert(reusable());releaseMedia();\n            for(auto& s:state)s.store(idle,std::memory_order_relaxed);\n            auto* p=::new')])
# Need assert available independently of other source header include order.
edit(pool,[('#include "PadOwnedPool0928.h"','#include "PadOwnedPool0928.h"\n#include <cassert>')])
p=root/cpp;s=p.read_text()
# Restore all actual custom read paths by copying the previously qualified
# original serial stack branches, not reimplementing the oscillator.
a=s.index('    const auto noteTileStep');b=s.index('    struct OwnedNote',a)
serial=s[a:b]
a=s.index('    const auto makeOwnedStep');b=s.index('    struct OwnedAgePacket',a)
owned=s[a:b]
def only(old,new):
 global owned
 assert owned.count(old)==1,(old[:140],owned.count(old))
 owned=owned.replace(old,new)
# Snapshot pointers are non-owning; only custom window has them populated and
# publisher lifecycle is pinned before workers see the closure.
only('lowWeight=lowWeight.foundationRead()]','lowWeight=lowWeight.foundationRead(),ownedRawTable=diagnosticPadPinned&&(wave==30||secondWave==30)?renderTable.table.get():nullptr,ownedQuality=diagnosticPadPinned&&(wave==30||secondWave==30)?renderTable.quality.get():nullptr]')
def extract_read(s):return next(x for x in s.splitlines() if 'const auto readWave=' in x)
def pinned(t):return t.replace('renderTable.quality','ownedQuality').replace('renderTable.table','ownedRawTable')
only(extract_read(owned),pinned(extract_read(serial)))
start='                // Non-clean factory pads use the original raw harmonic'
end='                // Ordinary bandlimited built-in tables share the same two'
def region(t):return t[t.index(start):t.index(end,t.index(start))]
only(region(owned),pinned(region(serial)))
only('        // Built-in shape guard means this empty table can never be read.\n        // No actual media pointer/shared_ptr is captured by the owned step.','        // Custom source table pointers refer to the pinned immutable front.\n        // No audio-thread shared_ptr ownership or worker processor access.')
s=s[:a]+owned+s[b:]
# Ordered sum can be formed as each accepted note commits, in exactly the
# ascending original voice order, with the same scalar additions.
mark='    const auto commitOwned='
position=s.index(mark)
s=s[:position]+'''    struct OwnedFrameSum {
        float mid=0.f,side=0.f,cutoff=0.f,resonance=0.f;
        double inputPower=0.,outputPower=0.;
        void add(const NoteTileResult& r) noexcept {
            mid+=(r.l+r.r)*.5f;side+=(r.l-r.r)*.5f;
            inputPower+=r.inputPower;outputPower+=r.outputPower;
            cutoff=r.cutoff;resonance=r.resonance;
        }
    };
'''+s[position:]
old='        for(int j=0;j<n;++j){results[size_t(j)][slot]=outputTape[size_t(j)];if(!outputTape[size_t(j)].written)++diagnosticPadNoteTileCounts[5];}'
new='''        for(int j=0;j<n;++j){
            if constexpr(std::is_same_v<std::decay_t<decltype(results[0])>,OwnedFrameSum>)
                results[size_t(j)].add(outputTape[size_t(j)]);
            else results[size_t(j)][slot]=outputTape[size_t(j)];
            if(!outputTape[size_t(j)].written)++diagnosticPadNoteTileCounts[5];
        }'''
assert s.count(old)==1;s=s.replace(old,new)
# Compact exact fused variant, no expensive OwnedAgePacket arrays and
# no note-by-frame transpose. Existing 1024 reference is intact.
a=s.index('    struct WideTile {');b=s.index('    static_assert(sizeof(WideTile)',a)
wide=s[a:b]
compact=wide.replace('WideTile','CompactWideTile').replace('wideCapacity','256').replace('std::array<std::array<NoteTileResult,24>,256> ordered{};','std::array<OwnedFrameSum,256> ordered{};')
assert 'std::array<OwnedFrameSum,256>' in compact
s=s[:b]+compact+'    static_assert(sizeof(CompactWideTile)<=padwide0928::capacity&&alignof(CompactWideTile)<=64);\n'+s[b:]
old='const std::array<NoteTileResult,24>& results){'
assert s.count(old)==1;s=s.replace(old,'const auto& results){')
old='''        for(size_t k=0;k<voiceWork.count;++k){
            const auto& r=results[voiceWork.indices[k]];
            out+=(r.l+r.r)*.5f;side+=(r.l-r.r)*.5f;
            filterInputPower+=r.inputPower;filterOutputPower+=r.outputPower;
            visualCutoff=r.cutoff;visualResonance=r.resonance;
        }'''
assert s.count(old)==1
s=s.replace(old,'''        if constexpr(std::is_same_v<std::decay_t<decltype(results)>,OwnedFrameSum>){
            out=results.mid;side=results.side;filterInputPower=results.inputPower;
            filterOutputPower=results.outputPower;visualCutoff=results.cutoff;visualResonance=results.resonance;
        }else{
'''+old+'''
        }''')
old='''        const bool wideEligible=diagnosticPadWide&&padWidePool&&padWideCallerScratch&&
            wave>=0&&wave<=51&&secondWave>=0&&secondWave<=51&&wave!=30&&secondWave!=30&&filterMode>=0&&filterMode<7;'''
assert s.count(old)==1;s=s.replace(old,'''        const bool customWide=wave==30||secondWave==30;
        const bool wideEligible=diagnosticPadWide&&padWidePool&&padWideCallerScratch&&
            wave>=0&&wave<=51&&secondWave>=0&&secondWave<=51&&
            (!customWide||(diagnosticPadPinned&&renderTable.table&&renderTable.quality))&&filterMode>=0&&filterMode<7;''')
old='''            if(packetEligible){
                auto& tile=slot->construct<PacketTile>(step,n,makeOwnedPacketStep(),diagnosticPadIsland);
                renderWindow(tile);
            }else{
                auto& tile=slot->construct<WideTile>(step,n);
                renderWindow(tile);
            }'''
assert s.count(old)==1;s=s.replace(old,'''            // The compact renderer does NOT enable the failed approximate
            // source island. Its eligible custom source uses the unchanged
            // full-rate stack and all taps. Caller-only fallback owns front
            // synchronously, no publication pin needed for that scratch.
            auto pin=[&](){if(customWide){
                ++padPinnedCounts[1];
                if(publish){slot->holdMedia(mediaMailbox->pinCurrent());++padPinnedCounts[2];}
            }};
            if(packetEligible&&!customWide){
                auto& tile=slot->construct<PacketTile>(step,n,makeOwnedPacketStep(),diagnosticPadIsland);
                renderWindow(tile);
            }else if(diagnosticPadCompactWindow&&n<=256){
                auto& tile=slot->construct<CompactWideTile>(step,n);
                pin();++padPinnedCounts[0];
                if(voiceWork.count==24){
                    size_t released=0;for(size_t k=0;k<voiceWork.count;++k)released+=voices[voiceWork.indices[k]].released;
                    if(released==16)padPinnedCounts[3]+=uint64_t(n);
                }
                renderWindow(tile);
            }else{
                auto& tile=slot->construct<WideTile>(step,n);
                pin();renderWindow(tile);
            }''')
# No custom on smaller owned pool: unchanged safe serial fallback.
p.write_text(s)
edit(test,[
 ('if(mode!=255&&mode!=511&&mode!=1023)throw std::runtime_error("pad packet mode");','if(mode!=255&&mode!=2303&&mode!=3327)throw std::runtime_error("pad pinned mode");'),
 ('        p->usePadPacketForTesting((mode&256)!=0,(mode&512)!=0);','        p->usePadPacketForTesting(false,false);\n        p->usePadPinnedForTesting((mode&1024)!=0,(mode&2048)!=0);'),
 ('source_error_power,source_ref_power,source_max_error\\n','source_error_power,source_ref_power,source_max_error,compact_tiles,custom_wide_tiles,pinned_tiles,compact_full_frames\\n')])
# Output row inserted using actual existing statement.
p=root/test;s=p.read_text()
needle='for(auto x:p->padPacketSourceAuditForTesting())sum<<\',\'<<x;'
assert s.count(needle)==1,(needle,s.count(needle))
s=s.replace(needle,needle+'\n        for(auto x:p->padPinnedCountsForTesting())sum<<\',\'<<x;')
p.write_text(s)

# Compile and execute the lifetime/ordered-sum fixture with the actual
# Windows platform bridge, not solely local GCC. Research target only.
with (root/'CMakeLists.txt').open('a') as f:
 f.write("""
add_executable(SpaceInfinityPadPinnedStress0928 Tests/PadPinnedStress0928.cpp Source/PadWidePlatform0928.cpp)
target_include_directories(SpaceInfinityPadPinnedStress0928 PRIVATE Source)
target_compile_features(SpaceInfinityPadPinnedStress0928 PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(SpaceInfinityPadPinnedStress0928 PRIVATE /arch:AVX2 /fp:strict)
endif()
""")
