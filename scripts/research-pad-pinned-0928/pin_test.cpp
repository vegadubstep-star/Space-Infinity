#ifdef NDEBUG
#undef NDEBUG // actual release-configuration stress must retain assertions
#endif
#include "RealtimeMediaMailbox.h"
#include "PadWidePool0928.h"
#include <iostream>
#include <vector>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <random>
#include <thread>
#include <chrono>
#include <cstdint>
static thread_local bool track=false;
static std::atomic<uint64_t> allocations{0},deallocations{0};
void* operator new(std::size_t n){if(track)++allocations;if(auto p=std::malloc(n))return p;throw std::bad_alloc();}
void operator delete(void* p) noexcept {if(track&&p)++deallocations;std::free(p);}
void operator delete(void* p,std::size_t) noexcept {::operator delete(p);}
struct Snapshot {
    uint64_t generation;
    std::array<uint64_t,128> data;
    static std::atomic<uint64_t> destructed;
    explicit Snapshot(uint64_t g):generation(g){for(size_t i=0;i<data.size();++i)data[i]=(g+1)*928+i;}
    ~Snapshot(){++destructed;}
};
std::atomic<uint64_t> Snapshot::destructed{0};
using Mailbox=infinity::RealtimeMediaMailbox<Snapshot>;
using Pool=padwide0928::Pool;
static std::atomic<uint64_t> checked{0},lateChecked{0};
struct Job {
    const Snapshot* value;
    uint64_t generation;
    uint64_t epoch;
    std::array<uint64_t,24> output{};
    Job(const Snapshot& v,uint64_t e) noexcept:value(&v),generation(v.generation),epoch(e){}
    void execute(size_t k,const padowned0928::Status* state) noexcept {
        uint64_t x=0;int repeats=int((epoch+k)%5)+4;
        for(int r=0;r<repeats;++r){
            // Deliberately continue reading after cancellation, while a new
            // callback and writer can already be moving front/back slots.
            if(state&&r==1&&((epoch+k)%71==0))std::this_thread::sleep_for(std::chrono::microseconds(250));
            for(size_t j=0;j<value->data.size();++j){
                auto v=value->data[j];assert(v==(generation+1)*928+j);x+=v;
            }
            if(state&&state->load(std::memory_order_acquire)==padowned0928::cancelled)++lateChecked;
            ++checked;
        }
        output[k]=x;
    }
};
static uint64_t expected(uint64_t g,uint64_t e,size_t k){return ((g+1)*928*128+127*128/2)*((e+k)%5+4);}
struct R{float l,r,cutoff,resonance;double inputPower,outputPower;};
struct S{float mid=0,side=0,cutoff=0,resonance=0;double inputPower=0,outputPower=0;
 void add(const R& r){mid+=(r.l+r.r)*.5f;side+=(r.l-r.r)*.5f;inputPower+=r.inputPower;outputPower+=r.outputPower;cutoff=r.cutoff;resonance=r.resonance;}};
static void sumCheck(){
 std::mt19937 rng(928);std::uniform_real_distribution<float> d(-1,1);
 std::array<std::array<R,256>,24> a;
 std::array<S,256> sums{};
 for(int trial=0;trial<200;++trial){
   for(auto& n:a)for(auto& r:n)r={d(rng),d(rng),d(rng),d(rng),double(d(rng)),double(d(rng))};
   sums={};for(auto& n:a)for(size_t j=0;j<n.size();++j)sums[j].add(n[j]);
   for(size_t j=0;j<256;++j){S s{};for(size_t k=0;k<24;++k){auto& r=a[k][j];s.mid+=(r.l+r.r)*.5f;s.side+=(r.l-r.r)*.5f;s.inputPower+=r.inputPower;s.outputPower+=r.outputPower;s.cutoff=r.cutoff;s.resonance=r.resonance;}
     auto& v=sums[j];assert(v.mid==s.mid&&v.side==s.side&&v.inputPower==s.inputPower&&v.outputPower==s.outputPower&&v.cutoff==s.cutoff&&v.resonance==s.resonance);
   }
 }
}
int main(){
 sumCheck();
 const uint64_t publishCount=200000,epochs=18000;
 uint64_t duplicate=0,exact=0,fallback=0,pins=0;
 {
  Mailbox m(std::make_unique<const Snapshot>(0));
  auto pool=std::make_unique<Pool>(3,[](void(*f)(void*) noexcept,void* v,uint64_t* c) noexcept {track=true;f(v);track=false;c[0]=c[1]=c[2]=0;},true);
  auto scratch=std::make_unique<Pool::Slot>();
  std::atomic<bool> start{false};
  std::thread writer([&]{while(!start.load(std::memory_order_acquire))std::this_thread::yield();for(uint64_t i=1;i<=publishCount;++i){m.publish(std::make_unique<const Snapshot>(i));if(i%10==0)std::this_thread::yield();}});
  start.store(true,std::memory_order_release);
  track=true;
  for(uint64_t e=0;e<epochs;++e){
   auto& snapshot=m.acquire();auto* slot=pool->acquire();bool publish=!!slot;
   if(!publish){slot=scratch.get();++fallback;}
   auto& job=slot->construct<Job>(snapshot,e);
   if(publish){slot->holdMedia(m.pinCurrent());++pins;pool->publish(*slot,24);
    for(size_t k=0;k<24;++k)if(slot->claim(k)){job.execute(k,nullptr);slot->finish(k);}
    for(size_t k=0;k<24;++k){if(slot->completeOrCancel(k)){assert(job.output[k]==expected(job.generation,e,k));}
     else {++duplicate;Job copy(snapshot,e);copy.execute(k,nullptr);assert(copy.output[k]==expected(snapshot.generation,e,k));}
     ++exact;
    }
   }else for(size_t k=0;k<24;++k){job.execute(k,nullptr);assert(job.output[k]==expected(snapshot.generation,e,k));++exact;}
  }
  track=false;
  writer.join();pool->stop();auto ws=pool->workerStats();std::cout<<"workers "<<ws[0]<<" cancelled "<<ws[1]<<" ";
  assert(m.acquire().generation==publishCount);
 }
 assert(Snapshot::destructed.load()==publishCount+1);
 assert(exact==epochs*24&&duplicate>0&&lateChecked>0&&pins>0&&allocations==0&&deallocations==0);
 std::cout<<"snapshots "<<Snapshot::destructed<<" accepted "<<exact<<" pins "<<pins<<" duplicates "<<duplicate<<" fallback "<<fallback<<" checks "<<checked<<" after_cancel "<<lateChecked<<" new "<<allocations<<" delete "<<deallocations<<" exact_ordered_frames "<<200*256<<"\n";
}
