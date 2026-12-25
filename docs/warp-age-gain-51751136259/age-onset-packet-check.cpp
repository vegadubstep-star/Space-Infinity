// Local standalone header test, not actual native callback evidence.
// Compile against the header emitted by inject_warp_age_onset_filter_0928.py.
#include "AgeOnsetFilterProbe.h"
#include <cassert>
int main(){
 warpstudy::AgeOnsetFilterProbe p;p.prepare(2,true);
 for(unsigned age=1;age<=100;age++)
   for(unsigned n=0;n<101;n++){
     auto val=[](unsigned a,unsigned i) {return warpstudy::AgeOnsetFilterProbe::Packet{double(a*1000+i),float(i+100),float(i)/1000,float(i)/200,float(i)/100};};
     auto input=val(age,n);
     auto actual=p.tick(age%24,age,uint64_t(age)*1000+n,input);
     auto expected=n<32?input:val(age,n-32);
     if(n<32)expected.onset=0;
     assert(actual.g==expected.g&&actual.fc==expected.fc&&actual.onePole==expected.onePole&&actual.res==expected.res&&actual.onset==expected.onset);
   }
 assert(p.counts[0]==10100&&p.counts[1]==100&&p.counts[2]==3200&&p.counts[3]==6900&&p.counts[4]==6900&&p.counts[5]==6900&&p.counts[6]==6900);
}
