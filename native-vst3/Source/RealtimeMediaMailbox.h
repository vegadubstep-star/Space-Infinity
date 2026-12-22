#pragma once
#include <array>
#include <atomic>
#include <memory>
#include <cassert>

namespace infinity {
// SPSC latest-value mailbox: three owned slots, with one audio reader and
// externally serialized non-audio publishers. The audio reader only transfers
// slot ownership, never copies/destroys payloads, spins, or locks. A reference
// stays valid until the reader's next acquire(); intermediates may be coalesced.
// Destroy only after the audio callback and publisher have stopped.
template<class T> class RealtimeMediaMailbox {
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    static constexpr unsigned dirty=4, indexMask=3;
    std::array<std::unique_ptr<const T>,3> slots;
    std::atomic<unsigned> middle{1};
    unsigned front=0; // reader-owned
    unsigned back=2;  // publisher-owned
public:
    explicit RealtimeMediaMailbox(std::unique_ptr<const T> initial) {
        assert(initial); slots[front]=std::move(initial);
    }
    RealtimeMediaMailbox(const RealtimeMediaMailbox&)=delete;
    RealtimeMediaMailbox& operator=(const RealtimeMediaMailbox&)=delete;
    // Publisher only. Destruction of replaced snapshots occurs here.
    void publish(std::unique_ptr<const T> value) noexcept {
        assert(value);
        slots[back]=std::move(value);
        back=middle.exchange(back|dirty,std::memory_order_acq_rel)&indexMask;
    }
    // Reader only. Acquire at the start of rendering; stable until the next
    // acquire. If a publish races the dirty check it becomes visible next time.
    [[nodiscard]] const T& acquire() noexcept {
        if(middle.load(std::memory_order_acquire)&dirty)
            front=middle.exchange(front,std::memory_order_acq_rel)&indexMask;
        return *slots[front];
    }
};
}
