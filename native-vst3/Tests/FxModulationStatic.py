"""Regression checks for the FX modulation workflow (no JUCE or DAW required).

Exercises the actual source-selection and modulation-depth math with a small
adapter, and inspects the editor bindings and footer geometry. This is not a
native UI/host/DSP integration test.
"""
from pathlib import Path
import os
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1] / "Source"
editor = (root / "PluginEditor.cpp").read_text()
reset = (root / "SpaceStack" / "Reset.h").read_text()
suite = (root / "SpaceStackFx.cpp").read_text()
precision = (root / "ModulationPrecision.h").read_text()

# All sources address the existing processor route IDs, not duplicate parameters.
for token in (
    'lfo.description="INFINITY:LFO:"+juce::String(i)',
    'macro.description="INFINITY:MACRO:"+juce::String(i)',
    'const auto id="freeMacro"+juce::String(i)',
    'SliderAttachment>(processor.state,id,value)',
    'std::make_unique<LfoPane>(processor,i',
    'source.setVisible(rack);pageMacroAmounts[index].setVisible(rack)',
):
    assert token in editor, token
# Dropping must assign, select, repaint and avoid a modal inspector.
drop = suite[suite.index("bool dropModulation("):suite.index("void removeModulation(")]
assert 'native->dropModulation(source,"SS_"+p.paramID)' in drop
assert "selectedModSource" in drop and "control.repaint()" in drop
assert "inspectModulation(" not in drop and "enterModalState" not in drop
for token in (
    "depthHit(e.getEventRelativeTo(this).position)", "depthBadgeBounds()",
    "getDistanceFrom(b.getCentre())-radius", "itemDragEnter",
    "modulationDrag->setValueNotifyingHost", "modulationDrag->endChangeGesture()",
    "Remove selected modulation", "Zero selected modulation",
    "::modulationui::delta(pixels,name,e.mods.isShiftDown(),modulationStart)",
):
    assert token in reset, token
assert "assignFlexibleSource(source,slot,-1)" in suite
assert "destinationIndices.find(&parameter)" in suite
# The embedded rack still declines controls that would rebuild IR kernels.
for token in ('dynamic_cast<juce::AudioParameterFloat*>', '"irTone"', '"irStart"', '"irEnd"'):
    assert token in suite

# Test the real footer constants with logical canvas dimensions.
o, step = map(int, re.search(r"const int x=(\d+)\+i\*(\d+);", editor).groups())
lfo_x, lfo_step, lfo_w = map(int, re.search(r"pageLfoSources\[size_t\(i\)\]\.setBounds\((\d+)\+i\*(\d+),h-53,(\d+),28\)", editor).groups())
macro_w = int(re.search(r"pageMacroSources\[size_t\(i\)\]\.setBounds\(x,h-53,(\d+),28\)",editor).group(1))
value_x, value_w = map(int, re.search(r"pageMacroAmounts\[size_t\(i\)\]\.setBounds\(x\+(\d+),h-53,(\d+),28\)",editor).groups())
env_x,env_w=map(int,re.search(r"pageEnvSource\.setBounds\((\d+),h-53,(\d+),28\)",editor).groups())
cells = [(36,191),(env_x,env_x+env_w)]
cells += [(lfo_x+i*lfo_step,lfo_x+i*lfo_step+lfo_w) for i in range(3)]
for i in range(3):
    x=o+i*step
    cells += [(x,x+macro_w),(x+value_x,x+value_x+value_w)]
cells.sort()
assert all(a>=30 and b<=1250 and a<b for a,b in cells)
assert all(cells[i][1]<cells[i+1][0] for i in range(len(cells)-1))
print("FX footer, direct drop workflow and existing route bindings: PASS")

# Compile the actual source parser and amount sensitivity math against a
# tiny string/range adapter (no dependency on the DAW or GUI library).
parser = suite[suite.index("    static int selectedSource("):suite.index("    infinity_space_stack::Editor editor;")]
math = precision[precision.index("namespace modulationui {"):precision.index("inline float startingDepth")] + "}\n"
adapter = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <string>
namespace juce {
template<class T>T jlimit(T a,T b,T v){return std::clamp(v,a,b);}
struct String {
    std::string s;
    String(const char* x):s(x){} String(std::string x):s(std::move(x)){}
    bool operator==(const char* x)const{return s==x;}
    bool startsWith(const char* x)const{return s.rfind(x,0)==0;}
    String fromLastOccurrenceOf(const char* x,bool,bool)const{
        auto p=s.rfind(x);return p==std::string::npos?String(s):String(s.substr(p+std::strlen(x)));
    }
    int getIntValue()const{try{return std::stoi(s);}catch(...){return 0;}}
    static std::string lower(std::string v){for(auto& c:v)c=char(std::tolower(static_cast<unsigned char>(c)));return v;}
    bool containsIgnoreCase(const char* x)const{return lower(s).find(lower(x))!=std::string::npos;}
    bool endsWithIgnoreCase(const char* x)const{auto a=lower(s),b=lower(x);return a.size()>=b.size()&&a.compare(a.size()-b.size(),b.size(),b)==0;}
};
}
'''
tests = r'''
int main(){
    for(int i=0;i<3;++i){
        auto n=std::to_string(i);
        assert(selectedSource("INFINITY:MACRO:"+n)==i);
        assert(selectedSource("INFINITY:LFO:"+n)==i+3);
        assert(selectedSource("INFINITY:PERFORMANCE:"+n)==i+6);
    }
    assert(selectedSource("INFINITY:ENV:0")==9);
    assert(selectedSource("INFINITY:LFO:3")==-1);
    assert(selectedSource("not a source")==-1);
    for(auto name:{"Mix","Filter cutoff","Frequency Hz"}){
        const auto coarse=modulationui::delta(25,name,false,.25f);
        const auto fine=modulationui::delta(25,name,true,.25f);
        assert(coarse>0&&fine>0&&std::abs(fine*10-coarse)<1e-7f);
        assert(std::abs(modulationui::delta(-25,name,false,.25f)+coarse)<1e-7f);
    }
    assert(modulationui::delta(25,"Filter cutoff",false,.001f)
           <modulationui::delta(25,"Filter cutoff",false,.25f));
    std::cout<<"Source identity, signed amount and 10x fine drag: PASS\n";
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src=Path(tmp)/"fx.cpp"
    exe=Path(tmp)/("fx.exe" if os.name=="nt" else "fx")
    src.write_text(adapter+parser+math+tests)
    subprocess.run([os.environ.get("CXX","g++"),"-std=c++17",str(src),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
