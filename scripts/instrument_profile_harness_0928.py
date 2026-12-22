"""Turn a copy of the expanded stress harness into a targeted profiling test.
Use only alongside instrument_components.py in a separate diagnostic build."""
import pathlib,sys
p=pathlib.Path(sys.argv[1]);s=p.read_text()
def rep(a,b):
 global s
 if s.count(a)!=1:raise ValueError((a,s.count(a)))
 s=s.replace(a,b)
rep('#include "../Source/PluginProcessor.h"','#include "../Source/PluginProcessor.h"\n#include "../Source/RealtimeComponentProfile.h"')
rep('        for(int i=0;i<blocks;++i){\n            midi.clear();','        infinity::rtprofile::reset();\n        for(int i=0;i<blocks;++i){\n            midi.clear();')
rep('        if(peak<1.e-6f)throw std::runtime_error("silent test");','''        const auto file=out.getChildFile("profile-"+juce::String(rate)+"-"+juce::String(block)+"-"+juce::String(voices)+"-"+juce::String(notes)+"-"+juce::String(scenario)+"-"+juce::String(wave)+".csv");
        std::ofstream profileFile(file.getFullPathName().toStdString());
        infinity::rtprofile::write(profileFile);
        if(peak<1.e-6f)throw std::runtime_error("silent test");''')
start=s.index('    // Compact repeated ABBA harness.')
end=s.index('    return 0;',s.index('    // Explicit allocation-sensitive cases',start))
s=s[:start]+'''    for(int rate:{48000,96000}) {
        for(int count:{1,16})for(int notes:{1,8})for(int wave:{0,37})
            measure(rate,128,count,notes,0,wave,.75f,false);
        for(int scenario:{1,2,3,4,5,7,8,9,10,11,12,13,20,21,22,24,25,26,28})
            measure(rate,128,16,8,scenario,0,.75f,false);
        measure(rate,128,1,4,0,-1,0.f,false);
    }
'''+s[end:]
p.write_text(s)
