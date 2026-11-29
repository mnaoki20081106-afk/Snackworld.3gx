#pragma once

#include <CTRPluginFramework.hpp>
#include <initializer_list>
#include <vector>

namespace SW {

// 元の値を保存してから書き換え、Restore で元に戻すパッチ
class CodePatch {
public:
    CodePatch(u32 address, std::initializer_list<u32> words);
    CodePatch(u32 address, const u32 *words, u32 count);

    bool Apply(void);
    void Restore(void);
    bool IsApplied(void) const { return _applied; }

private:
    u32              _address;
    std::vector<u32> _data;
    std::vector<u32> _original;
    bool             _applied;
};

// 複数のパッチをまとめて当てる。複数のコードで共有するので参照カウントを持つ
class PatchSet {
public:
    PatchSet(std::initializer_list<CodePatch *> patches);

    void Acquire(void); // 最初の利用者で当てる
    void Release(void); // 最後の利用者で戻す

private:
    std::vector<CodePatch *> _patches;
    int                      _users;
};

// ARM の BL / B 命令を作る
constexpr u32 MakeBL(u32 from, u32 to) { return 0xEB000000 | (((to - (from + 8)) >> 2) & 0x00FFFFFF); }
constexpr u32 MakeB(u32 from, u32 to)  { return 0xEA000000 | (((to - (from + 8)) >> 2) & 0x00FFFFFF); }

} // namespace SW
