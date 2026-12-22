#include "RealtimeNoteQueue.h"
#include <thread>
#include <iostream>
#include <vector>
#include <cstdlib>
int main(){
    using Queue=infinity::RealtimeNoteQueue<8>;
    Queue q;
    int samples=128;
    std::vector<std::pair<Queue::Event,int>> result;
    auto emit=[&](Queue::Event e,int n){result.emplace_back(e,n);};
    // Relative timing crosses unsigned 32-bit millisecond rollover.
    if(!q.publish({0,100,0xfffffff0u})||!q.publish({0,0,0xfffffffau})||
       !q.publish({1,70,2u})||q.drain(samples,emit)!=3)return 1;
    if(result.size()!=3||result[0].second!=0||result[1].second<=0||result[2].second<=result[1].second||
        result[2].second>=samples)return 2;
    result.clear();
    // Saturation recovers to the final desired state rather than leaving a
    // formerly active GUI note stuck. No DAW notes are in the queue.
    for(unsigned i=0;i<8;++i)if(!q.publish({uint16_t(i+10),90,20+i}))return 3;
    if(q.publish({1,0,40}))return 4;
    unsigned total=q.drain(samples,emit);
    if(total!=9||q.desiredVelocity(1)!=0)return 5;
    bool foundOff=false;for(auto& e:result)if(e.first.key==1&&e.first.velocity==0)foundOff=true;
    if(!foundOff)return 6;
    // Reprepare must reassert a still-held UI key, not lose it.
    q.resetWhenStopped();result.clear();
    if(q.drain(samples,emit)!=8)return 9;
    if(!q.publish({10,0,41})||q.drain(samples,emit)!=1)return 10;
    // Deterministic producer write during overflow scan: already reconciled
    // key must not receive a duplicate note-on on the next callback.
    infinity::RealtimeNoteQueue<4> interleaved;
    for(unsigned i=0;i<5;++i)interleaved.publish({uint16_t(i),90,0});
    bool published=false;
    if(interleaved.drain(samples,[&](auto e,int){
        if(e.key==0){published=interleaved.publish({3,100,1});}
    })!=5||!published)return 11;
    if(interleaved.drain(samples,[&](auto,int){})!=0)return 12;
    if(!interleaved.publish({3,100,2})||interleaved.drain(samples,[&](auto,int){})!=1)return 13;
    // Concurrent SPSC transport, no overflow: producer waits only in this test;
    // consumer is exactly the production bounded drain.
    infinity::RealtimeNoteQueue<1024> concurrent;
    constexpr unsigned n=1000000;
    std::atomic<unsigned> consumed{0};std::atomic<bool> fail{false};
    std::thread producer([&]{
        for(unsigned i=0;i<n;++i){
            while(i-consumed.load(std::memory_order_acquire)>256)std::this_thread::yield();
            if(!concurrent.publish({uint16_t(i%2048),uint8_t((i%127)+1),i})){fail=true;return;}
        }
    });
    while(consumed.load(std::memory_order_relaxed)<n&&!fail){
        concurrent.drain(256,[&](auto e,int p){
            auto i=consumed.load(std::memory_order_relaxed);
            if(e.key!=i%2048||e.velocity!=(i%127)+1||e.time!=i||p<0||p>=256)fail=true;
            // increment only after the whole snapshot has been processed so
            // the producer cannot outrun actual release of the ring.
            consumed.store(i+1,std::memory_order_release);
        });
    }
    producer.join();
    if(fail||consumed!=n)return 7;
    std::cout<<"UI note queue ordering, wrap, overflow reconciliation and 1M concurrent edges passed\n";
}
