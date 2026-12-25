#include "TailAgeProbe.h"
#include <cassert>
#include <cstdio>
int main(){
 warpstudy::TailAgeProbe p;p.prepare(true,true);
 unsigned n=0;for(unsigned i=0;i<1000;i++){p.advance();for(unsigned s=0;s<24;s++){
  auto old=p.take(s,s%3==0);float expected=(i>=32&&i-32<950&&((i-32+s)%17==0))?float(s+1):0;
  assert(old.l==expected&&old.r==-expected);
  if(i<950&&(i+s)%17==0){p.send(s,float(s+1),-float(s+1),s%2);++n;}
 }p.finish();if(i>=982){for(unsigned s=0;s<24;s++){assert(p.due[s].l==0&&p.due[s].r==0);}}}
 assert(p.counts[0]+p.counts[1]==n&&p.counts[2]==n);printf("%u packets exact, %llu stranded emitted\n",n,(unsigned long long)p.counts[3]);
}
