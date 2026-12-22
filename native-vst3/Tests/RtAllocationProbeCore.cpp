#include "RtAllocationProbe.h"
#include <new>
#include <iostream>
#include <thread>
int main(){
    rtalloc::Counts counts,nested;
    {rtalloc::Scope s(counts);
     void* p=::operator new(27);::operator delete(p);
     void* q=::operator new[](128,std::align_val_t{64});::operator delete[](q,std::align_val_t{64});
     {rtalloc::Scope s2(nested);auto* z=::operator new[](11,std::nothrow);if(!z)return 1;::operator delete[](z);}
     auto* f=::operator new(19);::operator delete(f);
    }
    if(counts.allocations!=3||counts.bytes!=174||counts.deallocations!=3||nested.allocations!=1||nested.bytes!=11||nested.deallocations!=1)return 2;
    std::cout<<"C++ allocation probe scalar/array/aligned/nothrow/nested scopes passed\n";
}
