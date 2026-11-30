// C++ / SwHook.hpp / CTRPF 3gx / Snack World Update build — "which entry is under the cursor" hooks
#pragma once

#include <3ds/types.h>
#include <string>
#include <vector>

extern "C" {
    struct SwCursorRecord { u32 screen, index, kind, hitsItem, hitsMember, clears, hitsParty; };   // hits/clears: debug counters
    extern volatile SwCursorRecord g_swCursor;
}

namespace sw {

enum class CursorKind : u32 { None = 0, ItemList = 1, JaraHolder = 2, MemberList = 3, PartySnack = 4, PartyList = 5 };

struct CursorTarget {
    CursorKind kind = CursorKind::None;
    u32 handle = 0;                       // bits0-11 slot, 12-15 category (GetByHandle 0x1685FC)
    u32 Slot() const { return handle & 0xFFF; }
    u32 Category() const { return (handle >> 12) & 0xF;  }
};

// Patches the 3 sites (2 instructions each): item list 0x47D4C8, snack list 0x523C20, screen dtor 0x40F944. Every site is checked against its original words first;
// if any differs nothing is written. Returns the number of sites installed (0 or all).
int  InstallCursorHooks();
void RemoveCursorHooks();
bool CursorHooksInstalled();

// Reads the screen recorded by the hooks, else the jara holder's script variables (hook::Holder*): vtable must match the kind, index < +0xCD4,
// handle = *(u32 *)items[index]. False when nothing usable is recorded.
bool ReadCursorTarget(CursorTarget &out);

// Call every frame (entry function): notes which source changed most recently
// (hook stubs fired / holder variables changed / party variables changed).
void PollCursorSources();
// Every source that currently gives a target, most recently changed first. The caller tries them in order:
// a list screen left alive behind the holder must not win over the holder the player is looking at.
std::vector<CursorTarget> ReadCursorTargets();

// One line for an OSD notify (English): what the hooks recorded and why it was rejected.
std::string CursorDebugLine();
// Why the last OpenJaraEditorAt / OpenSnackEditorAt refused (empty = it did not refuse).
extern std::string g_openWhy;

} // namespace sw
