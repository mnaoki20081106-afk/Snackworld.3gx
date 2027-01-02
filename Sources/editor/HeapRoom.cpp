// C++ / HeapRoom.cpp / CTRPF 3gx — try the allocation and give it back
#include "HeapRoom.hpp"
#include <cstdlib>

namespace sw {

bool HeapRoom(size_t bytes)
{
    void *const volatile p = std::malloc(bytes + 0x10000);   // volatile: keep the compiler from removing the pair
    std::free(p);
    return p != nullptr;
}

} // namespace sw
