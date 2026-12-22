#include "LatestMoveMailbox.h"
#include <array>
#include <atomic>
#include <memory>
#include <thread>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <algorithm>
static thread_local bool audioThread=false;
static std::atomic<uint64_t> badDestroy{0},badCreate{0};
struct Data{
    uint64_t serial=0,tag=0;
    std::array<uint64_t,48> samples{};
    explicit Data(uint64_t id):serial(id),tag(id*0x9e3779b97f4a7c15ull){
        if(audioThread)++badCreate;
        for(size_t i=0;i<samples.size();++i)samples[i]=tag^(i*1315423911ull);
    }
    ~Data(){if(audioThread)++badDestroy;}
    bool valid()const{
        if(tag!=serial*0x9e3779b97f4a7c15ull)return false;
        for(size_t i=0;i<samples.size();++i)if(samples[i]!=(tag^(i*1315423911ull)))return false;
        return true;
    }
};
struct Packet {std::unique_ptr<Data> audio;double sampleRate=0;uint64_t serial=0;};
static Packet make(uint64_t i){return {std::make_unique<Data>(i),44100.+(i%3)*3900.,i};}
int main(){
    // deterministic newest-wins and empty poll
    {
        infinity::LatestMoveMailbox<Packet> m;
        if(m.consumeLatest([](auto&){std::abort();}))return 1;
        for(uint64_t i=1;i<=10;++i)m.publish(make(i));
        uint64_t serial=0;
        if(!m.consumeLatest([&](auto& p){serial=p.serial;})||serial!=10)return 2;
        if(m.consumeLatest([](auto&){std::abort();}))return 3;
    }
    constexpr uint64_t n=400000;
    for(int mode=0;mode<3;++mode){
        infinity::LatestMoveMailbox<Packet> m;
        std::atomic<bool> done{false},error{false};
        // Simulate downstream JUCE ownership handoff with a preallocated ring
        // of pointers; actual destruction takes place after consumer joins.
        std::vector<Data*> received(n);
        uint64_t count=0,last=0,empty=0;
        std::thread audio([&]{
            audioThread=true;
            while(!done.load(std::memory_order_acquire)||last!=n){
                if(!m.consumeLatest([&](Packet& p){
                    if(!p.audio||!p.audio->valid()||p.audio->serial!=p.serial||p.serial<=last||
                        p.sampleRate!=44100.+(p.serial%3)*3900.||count>=n){error=true;return;}
                    last=p.serial;received[count++]=p.audio.release();
                })){++empty;if(mode==1)std::this_thread::yield();}
                if(error.load())break;
                if(mode==2&&count%31==0)std::this_thread::yield();
            }
            audioThread=false;
        });
        std::thread writer([&]{
            for(uint64_t i=1;i<=n;++i){
                m.publish(make(i));
                if(mode==0&&i%7==0)std::this_thread::yield();
                if(mode==1&&i%97==0)std::this_thread::yield();
            }
            done.store(true,std::memory_order_release);
        });
        writer.join();audio.join();
        for(uint64_t i=0;i<count;++i)delete received[i];
        if(error||last!=n||badDestroy||badCreate){std::fprintf(stderr,"ownership or integrity failure mode %d\n",mode);return 4;}
        std::printf("mode %d: published %llu received %llu final %llu empty polls %llu audio create/destroy %llu/%llu\n",mode,(unsigned long long)n,(unsigned long long)count,(unsigned long long)last,(unsigned long long)empty,(unsigned long long)badCreate.load(),(unsigned long long)badDestroy.load());
    }
}
