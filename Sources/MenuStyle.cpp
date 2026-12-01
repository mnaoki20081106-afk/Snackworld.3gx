// C++20 / MenuStyle.cpp / CTRPF 3gx / Snack World — 一覧での描き方の印
#include "MenuStyle.hpp"
#include <unordered_map>

namespace CTRPluginFramework {
namespace {
std::unordered_map<const MenuEntry *, bool> &GearChecks() {   // entry -> 設定済み
    static std::unordered_map<const MenuEntry *, bool> m;
    return m;
}
}

MenuEntry *AsGearCheck(MenuEntry *entry) {
    if (entry != nullptr) GearChecks().emplace(entry, false);
    return entry;
}

void SetGearConfigured(MenuEntry *entry) {
    auto it = GearChecks().find(entry);
    if (it != GearChecks().end()) it->second = true;
}

bool IsGearCheckUnset(const MenuEntry *entry) {
    const auto &m = GearChecks();
    const auto it = m.find(entry);
    return it != m.end() && !it->second && !entry->IsActivated();
}
}
