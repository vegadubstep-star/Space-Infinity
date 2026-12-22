#include "RealtimeMediaMailbox.h"
#include <thread>
#include <vector>
#include <iostream>
#include <cstdint>

namespace {
std::atomic<int> alive{0},destroyed{0},readerDestruction{0};
thread_local bool isAudioReader=false;
struct Payload{
    uint64_t generation;
    std::array<uint64_t,256> values;
    explicit Payload(uint64_t g):generation(g){++alive;for(size_t i=0;i<values.size();++i)values[i]=g*311+i;}
    ~Payload(){if(isAudioReader)++readerDestruction;--alive;++destroyed;}
    bool valid()const{for(size_t i=0;i<values.size();++i)if(values[i]!=generation*311+i)return false;return true;}
};
}
int main(){
    constexpr uint64_t updates=300000;
    std::atomic<bool> started{false},done{false};
    std::atomic<int> failures{0};
    uint64_t finalRead=0,reads=0;
    {
        infinity::RealtimeMediaMailbox<Payload> box(std::make_unique<const Payload>(0));
        // Audio callback can run before any publication.
        if(box.acquire().generation!=0)return 1;
        std::thread reader([&]{
            isAudioReader=true; started.store(true,std::memory_order_release);
            uint64_t prior=0;
            do {
                auto& payload=box.acquire();
                if(payload.generation<prior||!payload.valid())++failures;
                prior=payload.generation;
                if((++reads&63)==0)std::this_thread::yield();
                // Writer can publish arbitrarily often while this reference is live.
                if(payload.generation!=prior||!payload.valid())++failures;
            }while(!done.load(std::memory_order_acquire)||prior!=updates);
            finalRead=prior;isAudioReader=false;
        });
        while(!started.load(std::memory_order_acquire))std::this_thread::yield();
        for(uint64_t i=1;i<=updates;++i) {
            box.publish(std::make_unique<const Payload>(i));
            if(alive.load()>3)++failures;
            if((i&255)==0)std::this_thread::yield();
        }
        done.store(true,std::memory_order_release);
        reader.join();
    }
    std::cout<<"updates="<<updates<<" reads="<<reads<<" final="<<finalRead<<" failures="<<failures<<" destroyed="<<destroyed<<" audio_destructors="<<readerDestruction<<" live="<<alive<<"\n";
    return failures||readerDestruction||alive||destroyed!=updates+1||finalRead!=updates?1:0;
}
