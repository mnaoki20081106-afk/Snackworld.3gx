// C++20 / MenuStyle.cpp / CTRPF 3gx / Snack World — 一覧での描き方の印
#include "MenuStyle.hpp"
#include <algorithm>
#include <vector>

namespace CTRPluginFramework {
namespace {
std::vector<const MenuEntry *> &GearChecks() {
    static std::vector<const MenuEntry *> v;
    return v;
}
}

MenuEntry *AsGearCheck(MenuEntry *entry) {
    if (entry != nullptr && !IsGearCheckEntry(entry)) GearChecks().push_back(entry);
    return entry;
}

bool IsGearCheckEntry(const MenuEntry *entry) {
    const auto &v = GearChecks();
    return std::find(v.begin(), v.end(), entry) != v.end();
}
}
