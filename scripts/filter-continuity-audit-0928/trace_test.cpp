#include "FilterContinuityTrace0928.h"
#include <cassert>
int main(){
 filteraudit0928::Trace t;t.staticAfter=2;
 {filteraudit0928::Scope s(t);for(int i=0;i<8;++i){t.tick();const float fc=i<3?500.f:1000.f;t.observe(0,1,60,5,0,false,false,fc,500,500,0,0,0,.5f,.1f);t.audio(0,1,.1f,.05f,.0f);}assert(filteraudit0928::trace==&t);}
 assert(!filteraudit0928::trace);assert(t.visits==8&&t.sameGeneration==7&&t.newGeneration==1&&t.maxTarget==1&&t.positiveTarget10==1&&t.invalid==0);
 assert(t.targetEvent.before.age==3&&t.targetEvent.after.age==4&&t.maxSmooth==0);
 t.tick();t.observe(0,2,64,1,0,false,false,200,200,200,0,0,0,0,0);assert(t.newGeneration==2&&t.maxTarget==1);
}
