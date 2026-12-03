// C++ / HeapRoom.hpp / CTRPF 3gx / Snack World — "is there room for this allocation" before allocating
#pragma once

#include <cstddef>

namespace sw {

// True when `bytes` plus a 64 KB reserve can be allocated as one block right now: it really tries malloc (which
// returns nullptr instead of aborting) and frees it again. Call it before a large std::vector / std::string allocation;
// when it says no, skip the load (no name / no picture) instead of letting operator new abort the plugin.
bool HeapRoom(size_t bytes);

} // namespace sw
