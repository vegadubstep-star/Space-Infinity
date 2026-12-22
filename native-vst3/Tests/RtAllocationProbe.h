#pragma once
#include <cstddef>
#include <cstdint>
namespace rtalloc {
struct Counts {
    uint64_t allocations=0,bytes=0,deallocations=0;
    Counts& operator+=(const Counts& o) noexcept {allocations+=o.allocations;bytes+=o.bytes;deallocations+=o.deallocations;return *this;}
};
// Only the smoke executable overrides global C++ operators. Production
// plugin binaries do not link this code. It does not intercept direct malloc.
extern thread_local Counts* active;
class Scope {
public:
    explicit Scope(Counts& counts) noexcept:previous(active){active=&counts;}
    ~Scope(){active=previous;}
    Scope(const Scope&)=delete;Scope& operator=(const Scope&)=delete;
private: Counts* previous;
};
}
