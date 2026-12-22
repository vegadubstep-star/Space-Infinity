#include "../Source/RenderDispatchPolicy.h"
#include <array>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
struct Voice { bool active; int retireRemaining, source; };
int main(){
 using namespace infinity::renderdispatch;
 std::array<Voice,24> v{};
 unsigned long long cases=0;
 for(int src=0;src<5;++src)
 for(int a=0;a<5;++a)for(int b=0;b<5;++b)
 for(int kernel=0;kernel<6;++kernel)
 for(int packed=0;packed<5;++packed)for(int memo=0;memo<4;++memo)
 for(int note=0;note<24;++note)
 for(int status=0;status<4;++status){
   v={};v[note]={bool(status&1),status&2,3};
   Snapshot s{src,a,b,kernel,packed,memo};
   const bool expect=(src|a|b|kernel|packed|memo|status)==0;
   assert(eligible(s,v)==expect);
   assert(sourceOf<false>(v[note])==3);
   assert(sourceOf<true>(v[note])==0);
   ++cases;
 }
 // A source switch does not immediately make old sample/release state safe.
 Snapshot synth{0,0,0,0,0,0};v={};v[23]={true,0,0};assert(eligible(synth,v));
 v[0]={true,0,3};assert(!eligible(synth,v));v[0]={false,12,3};assert(!eligible(synth,v));v[0].retireRemaining=0;assert(eligible(synth,v));
 printf("render dispatch policy: %llu exhaustive cases passed; source switch/release guard passed\n",cases);
}
