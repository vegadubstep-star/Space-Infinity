#include "../../scripts/research-pad-wide-0928/PadWidePool0928.h"
#include <iostream>
#include <cassert>
#include <vector>
#include <cstdlib>
static thread_local uint64_t* track=nullptr;
void* operator new(size_t n){if(track){++track[0];track[1]+=n;}if(auto p=std::malloc(n))return p;throw std::bad_alloc();}
void operator delete(void* p)noexcept{if(track&&p)++track[2];std::free(p);}
void operator delete(void* p,size_t)noexcept{::operator delete(p);}
void probe(void(*fn)(void*)noexcept,void* data,uint64_t* c) noexcept {auto* prior=track;track=c;fn(data);track=prior;}
using namespace padowned0928;
struct Tile {
    std::array<uint64_t,jobs> input{},output{};
    bool stall=false;
    Tile(uint64_t epoch,bool slow) noexcept:stall(slow){for(size_t j=0;j<jobs;++j)input[j]=epoch*31+j;}
    static uint64_t calc(uint64_t x)noexcept{for(unsigned i=0;i<2048;++i)x=(x^(x>>17))*0xd6e8feb86659fd93ull;return x;}
    void execute(size_t j,const Status* state)noexcept{
        if(stall&&state&&j==0)std::this_thread::sleep_for(std::chrono::milliseconds(5));
        if(!state||state->load(std::memory_order_acquire)==running)output[j]=calc(input[j]);
    }
};
int main(int argc,char**){
 const bool wake=argc>1;
 auto p=std::make_unique<padwide0928::Pool>(4,&probe,wake);
 uint64_t tracked[3]{},duplicates=0,fallback=0,accepted=0,cancelAttempts=0;track=tracked;
 for(uint64_t i=0;i<12000;++i){
  auto* slot=p->acquire();const bool stall=i%17==0;
  if(!slot){++fallback;Tile t(i,false);for(size_t j=0;j<jobs;++j){t.execute(j,nullptr);assert(t.output[j]==Tile::calc(i*31+j));}continue;}
  auto& t=slot->construct<Tile>(i,stall);
  p->publish(*slot,jobs);
  if(stall)std::this_thread::sleep_for(std::chrono::microseconds(150));
  for(size_t j=0;j<jobs;++j)if(slot->claim(j)){t.execute(j,nullptr);slot->finish(j);}
  for(size_t j=0;j<jobs;++j) {
   uint64_t x;
   if(slot->completeOrCancel(j)){x=t.output[j];++accepted;}
   else {++duplicates;++cancelAttempts;Tile d(i,false);d.execute(j,nullptr);x=d.output[j];}
   assert(x==Tile::calc(i*31+j));
  }
 }
 track=nullptr;p->stop();auto w=p->workerStats();auto q=p->wakeStats();
 std::cout<<"epochs=12000 checked="<<12000*jobs<<" accepted="<<accepted<<" duplicate="<<duplicates<<" fallback="<<fallback<<" cancellation_attempts="<<cancelAttempts<<" worker_done="<<w[0]<<" worker_cancelled="<<w[1]<<" caller_alloc="<<tracked[0]<<"/"<<tracked[1]<<"/"<<tracked[2]<<" worker_alloc="<<w[2]<<"/"<<w[3]<<"/"<<w[4]<<"\n";
 assert(duplicates==w[1]&&w[0]>0&&accepted+duplicates==(12000-fallback)*jobs);
 std::cout<<"wake="<<wake<<" signals="<<q[0]<<" waits="<<q[1]<<" non_success="<<q[2]<<" worker_cpu_100ns="<<q[3]<<"\n";
 assert(q[0]==(wake?12000-fallback:0)&&q[3]>0);
 assert(tracked[0]==0&&tracked[1]==0&&tracked[2]==0&&w[2]==0&&w[3]==0&&w[4]==0);
}
