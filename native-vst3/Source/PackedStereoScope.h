#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
namespace infinity {
// The editor can derive the old mid, magnitude and energy values exactly
// from one coherent stereo pair. Avoid five audio-thread atomic stores.
// No decimation, display resolution loss, or change to the audible signal.
struct PackedStereoScope {
    static constexpr unsigned capacity=32768;
    static_assert(std::atomic<uint64_t>::is_always_lock_free);
    static_assert(sizeof(float)==sizeof(uint32_t));
    std::array<std::atomic<uint64_t>,capacity> frames{};
    PackedStereoScope() noexcept {reset();}
    static uint64_t pack(float left,float right) noexcept {
        uint32_t l,r;std::memcpy(&l,&left,4);std::memcpy(&r,&right,4);
        return uint64_t(l)|(uint64_t(r)<<32);
    }
    static std::array<float,2> unpack(uint64_t value) noexcept {
        const auto l=uint32_t(value),r=uint32_t(value>>32);
        std::array<float,2> pair;std::memcpy(&pair[0],&l,4);std::memcpy(&pair[1],&r,4);
        return pair;
    }
    void reset() noexcept {for(auto& value:frames)value.store(0,std::memory_order_relaxed);}
    void write(unsigned index,float left,float right) noexcept {
        frames[index%capacity].store(pack(left,right),std::memory_order_relaxed);
    }
    std::array<float,2> read(unsigned index) const noexcept {
        return unpack(frames[index%capacity].load(std::memory_order_relaxed));
    }
};
}
