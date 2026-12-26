#pragma once
#include <array>
#include <atomic>
#include <memory>
#include <cassert>
#include <vector>

namespace infinity {
// CI research: original latest-value SPSC transfer, plus optional bounded
// audio-owned worker pins. Publisher never modifies an immutable snapshot.
// A returned old slot can be moved to a publisher-owned retirement list;
// the pointed-to object is not moved or destroyed until its last pin drops.
// No audio shared_ptr ownership operation, lock, allocation or destruction.
template<class T> class RealtimeMediaMailbox {
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    static constexpr unsigned dirty=4,indexMask=3;
    struct Node {
        explicit Node(std::unique_ptr<const T> v):value(std::move(v)){}
        std::unique_ptr<const T> value;
        std::atomic<unsigned> pins{0};
    };
    std::array<std::unique_ptr<Node>,3> slots;
    std::vector<std::unique_ptr<Node>> retired; // publisher only
    std::atomic<unsigned> middle{1};
    unsigned front=0,back=2;
public:
    explicit RealtimeMediaMailbox(std::unique_ptr<const T> initial) {
        assert(initial);slots[front]=std::make_unique<Node>(std::move(initial));retired.reserve(8);
    }
    RealtimeMediaMailbox(const RealtimeMediaMailbox&)=delete;
    RealtimeMediaMailbox& operator=(const RealtimeMediaMailbox&)=delete;
    // Serialized non-audio publisher. No edit delay or loss relative to
    // original latest-value exchange. Allocation/reclamation is off audio.
    void publish(std::unique_ptr<const T> value) {
        assert(value);
        auto next=std::make_unique<Node>(std::move(value));
        for(size_t j=0;j<retired.size();) {
            if(retired[j]->pins.load(std::memory_order_acquire)==0){
                if(j+1!=retired.size())retired[j]=std::move(retired.back());retired.pop_back();
            }else ++j;
        }
        if(slots[back]&&slots[back]->pins.load(std::memory_order_acquire)!=0)
            retired.push_back(std::move(slots[back]));
        slots[back]=std::move(next);
        back=middle.exchange(back|dirty,std::memory_order_acq_rel)&indexMask;
    }
    [[nodiscard]] const T& acquire() noexcept {
        if(middle.load(std::memory_order_acquire)&dirty)
            front=middle.exchange(front,std::memory_order_acq_rel)&indexMask;
        return *slots[front]->value;
    }
    // Only audio caller, while front is still its exclusive slot. Release
    // via fetch_sub after all worker reads cease. No implicit destruction.
    [[nodiscard]] std::atomic<unsigned>* pinCurrent() noexcept {
        auto* p=&slots[front]->pins;p->fetch_add(1,std::memory_order_relaxed);return p;
    }
};
}
