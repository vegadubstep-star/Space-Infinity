"""Enable only the previously independently verified serial full-rate mode 7.
Never inject the speculative worker, note-tile or reduced-rate candidates.
Only this labelled experimental Windows workflow calls this injector.
"""
from pathlib import Path
root=Path('native-vst3')
def rep(p,a,b):
    p=root/p;s=p.read_text()
    assert s.count(a)==1,(p,a,s.count(a));p.write_text(s.replace(a,b))
rep('Source/PluginProcessor.h','bool diagnosticPadTables=false,diagnosticCountPadTables=false;', 'bool diagnosticPadTables=true,diagnosticCountPadTables=false;')
rep('Source/PluginProcessor.h','bool diagnosticPadFrameBank=false;', 'bool diagnosticPadFrameBank=true;')
rep('Source/PluginProcessor.h','bool diagnosticGuardedLegacyLod=false;', 'bool diagnosticGuardedLegacyLod=true;')
rep('Source/PluginProcessor.h','bool diagnosticLegacyDependencies=false;', 'bool diagnosticLegacyDependencies=true;')
# Keep all long release voices; no transient load-dependent shedding.
rep('Source/PluginProcessor.h','adaptiveReleaseBudget{true}', 'adaptiveReleaseBudget{false}')
# In the counted run explicitly arm counters; mode 7 timed runs exercise
# constructor defaults for the four mode bits. Baseline mode 3 sets them.
p='Tests/PadStackQuick0928.h'
rep(p,'        p->usePadTablesForTesting(tables,count);\n        p->usePadFrameBankForTesting((mode&4)!=0);\n        p->useGuardedLegacyLodForTesting(dependencies);\n        p->useLegacyDependenciesForTesting(dependencies);',
'''        if(mode!=7 || count) {
            p->usePadTablesForTesting(tables,count);
            p->usePadFrameBankForTesting((mode&4)!=0);
            p->useGuardedLegacyLodForTesting(dependencies);
            p->useLegacyDependenciesForTesting(dependencies);
        }''')
rep('CMakeLists.txt','project(SpaceInfinity VERSION 0.9.27 LANGUAGES C CXX)', 'project(SpaceInfinity VERSION 0.9.28 LANGUAGES C CXX)')
with (root/'CMakeLists.txt').open('a') as f:
    f.write("""
# Independent installed-VST3 project-state host, not linked to the synth.
if(WIN32)
    juce_add_console_app(SpaceInfinityExperimentalStateHost PRODUCT_NAME "Infinity Experimental State Host")
    juce_generate_juce_header(SpaceInfinityExperimentalStateHost)
    target_sources(SpaceInfinityExperimentalStateHost PRIVATE Tests/ExperimentalStateHost0928.cpp)
    target_compile_definitions(SpaceInfinityExperimentalStateHost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(SpaceInfinityExperimentalStateHost PRIVATE juce::juce_audio_utils juce::juce_audio_processors)
endif()
""")
print('Experimental 0.9.28: serial full4x mode7 defaults; no worker or rate island, adaptive release budget off.')
