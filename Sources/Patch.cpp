#include "Patch.hpp"

namespace SW {
using namespace CTRPluginFramework;

CodePatch::CodePatch(u32 address, std::initializer_list<u32> words)
    : _address(address), _data(words), _original(words.size(), 0), _applied(false) {}

CodePatch::CodePatch(u32 address, const u32 *words, u32 count)
    : _address(address), _data(words, words + count), _original(count, 0), _applied(false) {}

bool CodePatch::Apply(void) {
    if (_applied)
        return true;
    const u32 size = _data.size() * sizeof(u32);
    _applied = Process::Patch(_address, _data.data(), size, _original.data());
    return _applied;
}

void CodePatch::Restore(void) {
    if (!_applied)
        return;
    Process::Patch(_address, _original.data(), _original.size() * sizeof(u32));
    _applied = false;
}

PatchSet::PatchSet(std::initializer_list<CodePatch *> patches) : _patches(patches), _users(0) {}

void PatchSet::Acquire(void) {
    if (_users++ == 0) {
        for (CodePatch *p : _patches)
            p->Apply();
    }
}

void PatchSet::Release(void) {
    if (_users <= 0)
        return;
    if (--_users == 0) {
        // フックを先に外してからケーブを戻す（逆順）
        for (auto it = _patches.rbegin(); it != _patches.rend(); ++it)
            (*it)->Restore();
    }
}
} // namespace SW
