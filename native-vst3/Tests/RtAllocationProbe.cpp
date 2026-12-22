#include "RtAllocationProbe.h"
#include <cstdlib>
#include <new>
#if defined(_MSC_VER)
#include <malloc.h>
#endif
namespace rtalloc {
thread_local Counts* active=nullptr;
static void account(std::size_t n) noexcept {if(active){++active->allocations;active->bytes+=n;}}
static void released(void* p) noexcept {if(p&&active)++active->deallocations;}
static void* alloc(std::size_t n) {
    auto actual=n?n:1;
    for(;;){if(auto* p=std::malloc(actual)){account(n);return p;}auto h=std::get_new_handler();if(!h)throw std::bad_alloc();h();}
}
static void* alignedAlloc(std::size_t n,std::size_t a) {
    auto actual=n?n:1;
    for(;;){
#if defined(_MSC_VER)
        auto* p=_aligned_malloc(actual,a);
#else
        void* p=nullptr;if(posix_memalign(&p,a,actual)!=0)p=nullptr;
#endif
        if(p){account(n);return p;}auto h=std::get_new_handler();if(!h)throw std::bad_alloc();h();
    }
}
static void freePlain(void* p) noexcept {released(p);std::free(p);}
static void freeAligned(void* p) noexcept {released(p);
#if defined(_MSC_VER)
    _aligned_free(p);
#else
    std::free(p);
#endif
}
}
void* operator new(std::size_t n){return rtalloc::alloc(n);}
void* operator new[](std::size_t n){return rtalloc::alloc(n);}
void operator delete(void* p) noexcept{rtalloc::freePlain(p);}
void operator delete[](void* p) noexcept{rtalloc::freePlain(p);}
void operator delete(void* p,std::size_t) noexcept{rtalloc::freePlain(p);}
void operator delete[](void* p,std::size_t) noexcept{rtalloc::freePlain(p);}
void* operator new(std::size_t n,std::align_val_t a){return rtalloc::alignedAlloc(n,std::size_t(a));}
void* operator new[](std::size_t n,std::align_val_t a){return rtalloc::alignedAlloc(n,std::size_t(a));}
void operator delete(void* p,std::align_val_t) noexcept{rtalloc::freeAligned(p);}
void operator delete[](void* p,std::align_val_t) noexcept{rtalloc::freeAligned(p);}
void operator delete(void* p,std::size_t,std::align_val_t) noexcept{rtalloc::freeAligned(p);}
void operator delete[](void* p,std::size_t,std::align_val_t) noexcept{rtalloc::freeAligned(p);}
void* operator new(std::size_t n,const std::nothrow_t&) noexcept{try{return rtalloc::alloc(n);}catch(...){return nullptr;}}
void* operator new[](std::size_t n,const std::nothrow_t&) noexcept{try{return rtalloc::alloc(n);}catch(...){return nullptr;}}
void operator delete(void* p,const std::nothrow_t&) noexcept{rtalloc::freePlain(p);}
void operator delete[](void* p,const std::nothrow_t&) noexcept{rtalloc::freePlain(p);}
void* operator new(std::size_t n,std::align_val_t a,const std::nothrow_t&) noexcept{try{return rtalloc::alignedAlloc(n,std::size_t(a));}catch(...){return nullptr;}}
void* operator new[](std::size_t n,std::align_val_t a,const std::nothrow_t&) noexcept{try{return rtalloc::alignedAlloc(n,std::size_t(a));}catch(...){return nullptr;}}
void operator delete(void* p,std::align_val_t,const std::nothrow_t&) noexcept{rtalloc::freeAligned(p);}
void operator delete[](void* p,std::align_val_t,const std::nothrow_t&) noexcept{rtalloc::freeAligned(p);}
