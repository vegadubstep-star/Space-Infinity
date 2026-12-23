from pathlib import Path
import difflib
D=Path('../../candidate24/temporal/patch-check/native-vst3')
P=Path('../../candidate23/packet')
def patch(name,old,new,path):
    Path(name).write_text(''.join(difflib.unified_diff(old.splitlines(True),new.splitlines(True),fromfile='a/'+path,tofile='b/'+path)))
p=P/'TableTime21.h';old=p.read_text()
new=old.replace('template<bool Scalar> void tableTime8','template<bool Scalar>\n#if !defined(_MSC_VER)\n__attribute__((target("avx2")))\n#endif\nvoid tableTime8')
assert new!=old
patch('c23-isa-fix.patch',old,new,'native-vst3/Source/TableTime21.h')
p=P/'PositivePair23.h';old=p.read_text()
new=old.replace('namespace infinity::tile23 {','namespace infinity::phase25 { struct CompactPair; }\nnamespace infinity::tile23 {')
new=new.replace('    bool saw;','    bool saw;\n    const phase25::CompactPair* compact=nullptr;')
patch('pair-view.patch',old,new,'native-vst3/Source/PositivePair23.h')
p=P/'PositivePair23.cpp';old=p.read_text()
new=old.replace('#include "TableTime21.h"','#include "TableTime21.h"\n#if defined(INFINITY_C25_PHASE_MAJOR_RESEARCH)\n#include "PhaseMajor25.h"\n#endif')
new=new.replace('        else tableTime8<false>', '''#if defined(INFINITY_C25_PHASE_MAJOR_RESEARCH)
        else if(b.compact)phase25::table8<4>(phases,b.ratios,b.logs,b.weights,b.stereo,rate,lod,top,b.frame,
            nullptr,nullptr,nullptr,b.compact,level,width,raw,side);
#endif
        else tableTime8<false>''')
patch('pair-kernel.patch',old,new,'native-vst3/Source/PositivePair23.cpp')
p=D/'Source/PluginProcessor.h';old=p.read_text()
new=old.replace('    bool refinedSoundEnabled()const', '''    // OFF by default. Only set with rendering stopped. Builds immutable
    // compact coefficients before publication; no lazy initialization in RT.
    void useCandidate25ForTesting(bool enabled);
    uint64_t candidate25StackFramesForTesting() const noexcept {return candidate25StackFrames;}
    bool refinedSoundEnabled()const''')
new=new.replace('    std::atomic<bool> candidate24Mode{false};','''    const infinity::phase25::CompactPair* candidate25Bank=nullptr;
    uint64_t candidate25StackFrames=0;
    std::atomic<bool> candidate24Mode{false};''')
patch('processor-header.patch',old,new,'native-vst3/Source/PluginProcessor.h')
p=D/'Source/PluginProcessor.cpp';old=p.read_text()
new=old.replace('#include "PluginProcessor.h"','#include "PluginProcessor.h"\n#if defined(INFINITY_C25_PHASE_MAJOR_RESEARCH)\n#include "PhaseMajor25.h"\n#endif')
anchor='#if defined(__aarch64__) || defined(_M_ARM64)\n// Shared immutable adjacent value/difference pairs'
assert anchor in new
new=new.replace(anchor,'''#if defined(INFINITY_C25_PHASE_MAJOR_RESEARCH) && (defined(__x86_64__) || defined(_M_X64))
const std::vector<infinity::phase25::CompactPair>& diagnosticCompactPairBank25(){
    // Called only by stopped-host offline setter. Original 17-frame bank
    // remains untouched, its 16 neighbouring pairs are immutable.
    static const auto packed=[]{
        juce::ScopedNoDenormals noDenormals;
        const auto& mip=builtinMipBank();
        std::vector<infinity::phase25::CompactPair> pairs(size_t(51*16));
        for(int shape=0;shape<51;++shape)for(int f=0;f<16;++f){
            const auto* a=mip.data()+(shape*17+f)*9*512;
            pairs[size_t(shape*16+f)].prepare(a,a+9*512);
        }
        return pairs;
    }();
    return packed;
}
#endif
'''+anchor)
anchor='void SpaceInfinityProcessor::useCandidate13ForTesting(int mode)'
assert anchor in new
new=new.replace(anchor,'''void SpaceInfinityProcessor::useCandidate25ForTesting(bool enabled){
    candidate25StackFrames=0;
#if defined(INFINITY_C25_PHASE_MAJOR_RESEARCH) && (defined(__x86_64__) || defined(_M_X64))
    candidate25Bank=enabled?diagnosticCompactPairBank25().data():nullptr;
#else
    (void)enabled;candidate25Bank=nullptr;
#endif
}
'''+anchor)
a='''        infinity::tile23::renderPreparedPair(v,count,tileStackBank,notes,'''
assert a in new
new=new.replace(a,'''        auto stackBank=tileStackBank;
#if defined(INFINITY_C25_PHASE_MAJOR_RESEARCH)
        if(candidate25Bank!=nullptr&&count==8){
            const auto* mip=builtinMipBank().data();
            for(size_t osc=0;osc<2;++osc){
                auto& bank=stackBank[osc];
                if(bank.saw||bank.frame.frameMix==0.f)continue;
                bool mixedLod=false;
                for(int t=0;t<count;++t)mixedLod=mixedLod||!notes[t].top[osc];
                if(!mixedLod)continue;
                const auto frameIndex=size_t(bank.frame.first-mip)/(9*512);
                const auto family=frameIndex/17,frame=frameIndex%17;
                // Original frame view indexes 0..15 for first frame.
                if(family>=51||frame>=16)continue;
                bank.compact=candidate25Bank+family*16+frame;
                candidate25StackFrames+=uint64_t(count);
            }
        }
#endif
        infinity::tile23::renderPreparedPair(v,count,stackBank,notes,''')
patch('processor-bank.patch',old,new,'native-vst3/Source/PluginProcessor.cpp')
p=D/'CMakeLists.txt';old=p.read_text()
anchor='# Isolate ISA-specific code. The detector and all other sources remain at the'
assert anchor in old
new=old.replace(anchor,'''option(INFINITY_C25_PHASE_MAJOR_RESEARCH "Build C25 immutable phase-major table diagnostic, default OFF" OFF)
if(INFINITY_C25_PHASE_MAJOR_RESEARCH)
    if(NOT INFINITY_C24_TEMPORAL_RESEARCH)
        message(FATAL_ERROR "C25 requires C24 temporal diagnostic")
    endif()
    target_sources(SpaceInfinity PRIVATE Source/PhaseMajor25.cpp)
    target_compile_definitions(SpaceInfinity PRIVATE INFINITY_C25_PHASE_MAJOR_RESEARCH=1)
    if(MSVC)
        if(CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT CMAKE_GENERATOR_PLATFORM MATCHES "ARM" AND NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64|aarch64)$")
            set_source_files_properties(Source/PhaseMajor25.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX2;/fp:precise")
        endif()
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        set_source_files_properties(Source/PhaseMajor25.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
    endif()
endif()
'''+anchor)
patch('cmake25.patch',old,new,'native-vst3/CMakeLists.txt')
