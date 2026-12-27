#include "FilterMatchTrace0928.h"
#include <cassert>
int main(){using namespace filtermatch0928;Trace t(1000,100),other(1000,100);
for(int i=0;i<1000;++i){ for(Trace* p:{&t,&other})p->voice(0,1,60,false,450.f,450.f,.3f,.1f,.2f,.08f,0,0);
t.frame(false,.1,.05,1,.2f,.1f);other.frame(true,.1,.05,.5f,.2f,.1f);}
for(int i=0;i<10;++i){auto& a=t.windows[i];auto& b=other.windows[i];assert(a.frames==100&&a.visits==100&&a.hash==b.hash&&a.invalid==0&&b.invalid==0&&a.input==b.input&&a.output==b.output&&a.pre==b.pre&&a.post==4*b.post&&b.loGain==.5f&&a.loTarget==450);}
assert(t.overflow==0&&other.overflow==0); }
