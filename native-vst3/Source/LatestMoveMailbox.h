#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <utility>
namespace infinity {
// Three-slot latest-wins ownership exchange. Exactly one serialized
// non-realtime producer and one audio consumer. No spin, lock, shared_ptr
// destruction, or allocation in the handoff. A producer can replace stale
// unconsumed updates, as the previous pending-IR slot did.
//
// The returned consumer slot stays private to the consumer through its use.
// It is only released to the producer on the *next* successful exchange.
// The producer alone overwrites/reclaims displaced slot payloads.
// The consumer must transfer ownership to an RT-safe downstream API or read
// in-place; it must not retain a reference across subsequent consumes.
template<class T>
class LatestMoveMailbox {
    static constexpr uint32_t ready=4, indexMask=3;
    static_assert(std::atomic<uint32_t>::is_always_lock_free,"RT index exchange must be lock-free");
    std::array<T,3> slots{};
    // Separate hot atomics/producer/consumer indices to avoid false sharing.
    alignas(64) std::atomic<uint32_t> middle{1};
    alignas(64) uint32_t producer=2;
    alignas(64) uint32_t consumer=0;
public:
    LatestMoveMailbox()=default;
    LatestMoveMailbox(const LatestMoveMailbox&)=delete;
    LatestMoveMailbox& operator=(const LatestMoveMailbox&)=delete;
    void publish(T&& next) {
        slots[producer]=std::move(next); // producer may reclaim old payload
        producer=middle.exchange(producer|ready,std::memory_order_acq_rel)&indexMask;
    }
    template<class Use> bool consumeLatest(Use&& use) {
        if((middle.load(std::memory_order_acquire)&ready)==0)return false;
        consumer=middle.exchange(consumer,std::memory_order_acq_rel)&indexMask;
        std::forward<Use>(use)(slots[consumer]);
        return true;
    }
};
}
