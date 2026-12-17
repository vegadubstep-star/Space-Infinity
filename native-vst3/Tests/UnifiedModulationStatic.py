"""Shared synth/rack modulation regressions, independent of GUI/DAW runtime."""
from pathlib import Path
import os
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]/"Source"
shared=(root/"ModulationAffordance.h").read_text()
synth=(root/"WorkflowControls.h").read_text()
rack=(root/"SpaceStack/Reset.h").read_text()
editor=(root/"PluginEditor.cpp").read_text()
for code in (synth,rack):
    for token in ("modulationui::affordance", "modulationui::depthHit",
                  "modulationui::paintDepth", "modulationui::paintDropHighlight",
                  "modulationui::wheelDepthDelta", "Zero selected modulation",
                  "Invert selected modulation", "Remove selected modulation",
                  "KeyPress::escapeKey"):
        assert token in code, token
assert 'if(isInterestedInDragSource(s)&&processor->dropModulation' in synth
assert 'if(isInterestedInDragSource(d))' in rack
assert 'ModulationPopupContent::hasDestination(*content)' in editor
assert all(x in editor for x in ('INFINITY:LFO:', 'INFINITY:MACRO:', 'INFINITY:ENV:0','INFINITY:PERFORMANCE:'))
assert 'const bool rack=fxPage;' in editor
assert 'if(auxiliaryPage!=2)showPage(3)' in editor
assert 'hasFlexibleModulationRoutes()' in synth
assert 'if(!workbench)for(int target' in editor
print("Shared gestures, source availability, direct drop and legacy overlay: PASS")

# Test production geometry functions using a tiny JUCE-compatible adapter.
adapter=r'''
#include <cassert>
#include <cmath>
#include <algorithm>
#include <iostream>
namespace juce {
template<class T>T jmin(T a,T b){return std::min(a,b);}
template<class T>struct Point {
    T x{},y{};
    Point<int> roundToInt()const{return {int(std::round(x)),int(std::round(y))};}
    float getDistanceFrom(Point<T> p)const{return std::hypot(x-p.x,y-p.y);}
};
template<class T>struct Rectangle {
    T x{},y{},w{},h{};
    T getX()const{return x;} T getY()const{return y;}
    T getWidth()const{return w;} T getHeight()const{return h;}
    Point<T> getCentre()const{return {x+w/T(2),y+h/T(2)};}
    bool isEmpty()const{return w<=0||h<=0;}
    bool contains(Point<T> p)const{return p.x>=x&&p.x<x+w&&p.y>=y&&p.y<y+h;}
    Rectangle<T> reduced(T a)const{return {x+a,y+a,std::max(T(0),w-2*a),std::max(T(0),h-2*a)};}
    Rectangle<T> getIntersection(Rectangle<T> r)const{
        T left=std::max(x,r.x),top=std::max(y,r.y);
        return {left,top,std::max(T(0),std::min(x+w,r.x+r.w)-left),std::max(T(0),std::min(y+h,r.y+r.h)-top)};
    }
    Rectangle<float> toFloat()const{return {float(x),float(y),float(w),float(h)};}
    Rectangle<T> removeFromTop(T n){n=std::min(n,h);Rectangle<T> r{x,y,w,n};y+=n;h-=n;return r;}
    Rectangle<T> removeFromRight(T n){n=std::min(n,w);Rectangle<T> r{x+w-n,y,n,h};w-=n;return r;}
};
struct Slider;
struct Layout { Rectangle<int> sliderBounds; };
struct LookAndFeel { Layout layout;Layout getSliderLayout(Slider&){return layout;} };
struct Slider {
    Rectangle<int> bounds;LookAndFeel look;bool rotary;
    LookAndFeel& getLookAndFeel(){return look;}
    Rectangle<int> getLocalBounds()const{return bounds;}
    bool isRotary()const{return rotary;}
};
}
'''
geometry=shared[shared.index('namespace modulationui {'):shared.index('inline juce::String sourceTag')]+'}\n'
tests=r'''
int main(){
    using namespace juce;
    using namespace modulationui;
    Slider rotary{{0,0,80,70},{{{0,0,80,50}}},true};
    auto a=affordance(rotary);
    assert(a.radius>8);
    assert(depthHit(a,{40+a.radius,25}));
    assert(depthHit(a,{68,8}));
    assert(!depthHit(a,{40,25})); // base value remains independently adjustable
    assert(!depthHit(a,{40,59})); // numeric entry box
    Slider linear{{0,0,100,20},{{{0,0,60,20}}},false};
    auto b=affordance(linear);
    assert(b.badge.isEmpty());
    assert(depthHit(b,{10,2}));
    assert(!depthHit(b,{10,10}));
    assert(!depthHit(b,{80,2}));
    Slider tall{{0,0,130,34},{{{0,0,82,34}}},false};
    auto c=affordance(tall);
    assert(!c.badge.isEmpty());
    assert(depthHit(c,{73,7}));
    assert(!depthHit(c,{40,20}));
    assert(!depthHit(c,{100,7}));
    Slider small{{0,0,30,40},{{{0,0,30,20}}},true};
    assert(!depthHit(affordance(small),{15,21}));
    std::cout<<"Rotary, linear, short-edge and numeric-entry hit geometry: PASS\n";
}
'''
with tempfile.TemporaryDirectory() as td:
    src=Path(td)/"geometry.cpp"
    out=Path(td)/("geometry.exe" if os.name=="nt" else "geometry")
    src.write_text(adapter+geometry+tests)
    subprocess.run([os.environ.get("CXX","g++"),"-std=c++17",str(src),"-o",str(out)],check=True)
    subprocess.run([str(out)],check=True)
