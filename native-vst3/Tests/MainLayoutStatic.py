"""Static geometry/parameter checks for the 1280x868 main editor.

This is deliberately not a GUI or host test. It evaluates the actual MainLayout
helper using a minimal rectangle adapter, and checks the intended control rows.
Run with Python 3 and a C++17 compiler; see the manual smoke-test checklist.
"""
from pathlib import Path
import os
import subprocess
import tempfile
source_dir = Path(__file__).resolve().parents[1] / 'Source'
cpp = (source_dir / 'PluginEditor.cpp').read_text()
workbench = (source_dir / 'MainWorkbench.h').read_text()
header = (source_dir / 'PluginEditor.h').read_text()
layout = cpp[cpp.index('struct MainLayout {'):cpp.index('juce::Rectangle<int> effectRowBounds')]
adapter = r'''
#include <cassert>
#include <array>
#include <iostream>
namespace juce {
template<class Int> struct Rectangle {
    Int x=0,y=0,w=0,h=0;
    Int getX() const{return x;} Int getY() const{return y;}
    Int getWidth() const{return w;} Int getHeight() const{return h;}
    Int getRight() const{return x+w;} Int getBottom() const{return y+h;}
    bool contains(Rectangle r)const {
        return r.x>=x&&r.y>=y&&r.getRight()<=getRight()&&r.getBottom()<=getBottom();
    }
    bool overlaps(Rectangle r)const {
        return x<r.getRight()&&r.x<getRight()&&y<r.getBottom()&&r.y<getBottom();
    }
};
}
'''
test = r'''
int main() {
    using R=juce::Rectangle<int>;
    const auto l=mainLayout(1280,868);
    std::array top{l.oscillators[0],l.oscillators[1],l.filter};
    std::array bottom{l.performance,l.voice,l.noise,l.sub};
    for (const auto& r:top) assert((R{30,120,1220,338}.contains(r)));
    for (const auto& r:bottom) {
        assert(l.macros.contains(r)); assert(r.h==108);
        assert(r.y>=l.envelope.getBottom()+8);
    }
    for(size_t i=0;i<top.size();++i)for(size_t j=i+1;j<top.size();++j)
        assert(!top[i].overlaps(top[j]));
    for(size_t i=0;i<bottom.size();++i)for(size_t j=i+1;j<bottom.size();++j)
        assert(!bottom[i].overlaps(bottom[j]));
    assert(l.sub.getRight()==1250);
    for(auto osc:l.oscillators) {
        const int x=osc.x+8,y=osc.y+8,w=osc.w-16;
        const std::array rows{
            R{osc.x+13,osc.y+36,osc.w-26,96},
            R{x,y+128,w,23}, R{x,y+155,w,22},
            R{x+4,y+180,w-8,68}, R{x+4,osc.getBottom()-78,w-8,68}
        };
        for(size_t i=0;i<rows.size();++i) {
            assert(osc.contains(rows[i]));
            for(size_t j=i+1;j<rows.size();++j)assert(!rows[i].overlaps(rows[j]));
        }
        assert(w-(130+4+54+6+130+4)>=45);
        assert((w-8)/5-4>=55);
    }
    const auto f=l.filter;
    const std::array filterRows{
        R{f.x+70,f.y+5,f.w-78,21},
        R{f.x+8,f.y+29,f.w-139,99},
        R{f.x+7,f.y+144,f.w-14,70},
        R{f.x+7,f.y+221,f.w-14,70},
        R{f.x+9,f.getBottom()-43,f.w-18,12},
        R{f.x+5,f.getBottom()-28,f.w-10,22}
    };
    for(size_t i=0;i<filterRows.size();++i) {
        assert(f.contains(filterRows[i]));
        for(size_t j=i+1;j<filterRows.size();++j)assert(!filterRows[i].overlaps(filterRows[j]));
    }
    std::cout<<"Main editor section, oscillator row and filter row geometry: PASS\n";
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / 'layout.cpp'
    exe = Path(tmp) / ('layout.exe' if os.name == 'nt' else 'layout')
    src.write_text(adapter + layout + test)
    subprocess.run([os.environ.get('CXX','g++'), '-std=c++17', str(src), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
# Verify specific wiring and conditional-display contracts. Parameter IDs stay
# the original APVTS IDs; MIDI state/preset DSP is not modified by this pass.
for token in ('prefix+"Warp"', 'prefix+"WarpAmount"', '+"UnisonMode"',
              'set("manualUnison",1.f)', 'juce::dontSendNotification',
              'warpAmounts[index].setVisible(oscillator)', 'warpModes[index].setVisible(oscillator)',
              'unisonModes[index].setVisible(oscillator)', 'warpAmounts[size_t(target-26)]',
              'layout.voice', 'noiseBounds=layout.noise', 'subPanel->setBounds(layout.sub)'):
    assert token in cpp, token
assert 'const int order[]{3,4,5,0,1,2},count=allMacros?6:3;' in workbench
assert 'pan.setVisible(tall);' in workbench
assert 'p.state,"noiseMode",mode' in workbench  # Advanced noise still uses the legacy parameter.
assert 'transitionButton' not in cpp and 'transitionButton' not in header
assert 'noiseMode' not in header
assert 'outputScope()' not in cpp
print('Direct bindings, contextual visibility and specialist-control retention: PASS')
