#pragma once
#include <array>
#include <atomic>
#include <memory>
#include <cassert>
#include <cstdint>

// Research adaptation of the repository's original SPSC three-slot mailbox.
// Audio reader may pin its current immutable snapshot for a bounded job pool.
// A single non-audio publisher owns destruction and may coalesce pending edits.
// No audio-thread shared_ptr destruction, allocation, lock, spin or wait.
namespace infinity {
template<class T> class PinnedMediaMailbox {
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    static constexpr unsigned dirty=4,indexMask=3;
    std::array<std::unique_ptr<const T>,3> slots;
    std::array<std::atomic<unsigned>,3> pins{};
    std::unique_ptr<const T> pending; // publisher-owned only
    std::atomic<unsigned> middle{1};
    unsigned front=0,back=2;
public:
    struct Lease {
        const T* value=nullptr;
        unsigned slot=0;
        // Explicit single owner; copy/retire only under a proven job-pool
        // ownership protocol. No implicit destructor on the audio thread.
    };
    explicit PinnedMediaMailbox(std::unique_ptr<const T> initial){assert(initial);for(auto& pin:pins)pin.store(0,std::memory_order_relaxed);slots[front]=std::move(initial);}
    PinnedMediaMailbox(const PinnedMediaMailbox&)=delete;
    PinnedMediaMailbox& operator=(const PinnedMediaMailbox&)=delete;
    // Publisher only. If its back slot remains pinned, retain/coalesce the
    // latest requested edit, and retry later on a non-audio thread.
    bool publish(std::unique_ptr<const T> value) noexcept {
        assert(value);pending=std::move(value);
        return flush();
    }
    bool flush() noexcept {
        if(!pending)return true;
        if(pins[back].load(std::memory_order_acquire)!=0)return false;
        slots[back]=std::move(pending);
        back=middle.exchange(back|dirty,std::memory_order_acq_rel)&indexMask;
        return true;
    }
    // The single audio caller owns front until its next exchange. Publication
    // cannot overwrite it before that release. The pin is visible to the
    // publisher before the old front can return to publisher ownership.
    [[nodiscard]] Lease acquire() noexcept {
        if(middle.load(std::memory_order_acquire)&dirty)front=middle.exchange(front,std::memory_order_acq_rel)&indexMask;
        pins[front].fetch_add(1,std::memory_order_relaxed);
        return {slots[front].get(),front};
    }
    // Only once, after ALL users of this lease are done. May be called on the
    // audio thread or a worker, no payload destruction happens here.
    void release(Lease& lease) noexcept {
        assert(lease.value&&lease.slot<3);
        const auto old=pins[lease.slot].fetch_sub(1,std::memory_order_release);assert(old>0);
        lease={};
    }
};
}
