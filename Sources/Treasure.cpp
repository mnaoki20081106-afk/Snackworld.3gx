// C++20 / Treasure.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update v5 — お宝ハック: 報酬スロット 1〜4
//
// 報酬を渡す所（0x5E88DC〜0x5E8944、実機の BP: 0x5203D4 の呼び出し元のスタックに 0x5E8908）:
//   r5 = [[0x804D30]+0x10] + 0x44   … 報酬のアイテム ID（マスターID）4 個
//   for i = 0..3: id = [r5+i*4] → 0x679458(id) の +0xC が 0x3C / 0x46 なら飛ばす → 0x678B24(id, 1) で 1 個渡す
// ON の間、この 4 個のうち設定したスロットに選んだ ID を書き続ける（ゲームは報酬ごとに 0x5E9C2C〜 で消す / 入れ直す）。
// 設定（⚙️）: ジャラ一覧から選ぶ（ジャラエディターと同じ画面）/ 持ち物一覧でカーソルが合っているもの。
// アイテムリストのカーソル: ネイティブ 0x47D1F4 の要素 [screen+0xCD8+i*4]+4 = マスター、マスター+0 = ID（sw::ReadItemListMaster）。
#include "Cheats.hpp"
#include "Game.hpp"
#include "MenuStyle.hpp"
#include "Editor.hpp"
#include "JaraEditor.hpp"
#include "SwHook.hpp"
#include <string>

namespace SW {
using namespace CTRPluginFramework;
using sw::CursorHooksInstalled;
using sw::InstallCursorHooks;
using sw::PickJaraForReward;
using sw::CursorJaraId;
using sw::RestoreEditorMenuScreens;

namespace {
constexpr u32 kRewardGlobal = 0x00804D30;
constexpr u32 kRewardIds    = 0x44;

struct SlotArg {
    int index;
    u32 id = 0;
    bool set = false;
    std::string name;
};

u32 RewardArray() {
    u32 g = 0, obj = 0;
    if (!Process::Read32(kRewardGlobal, g) || g < 0x08000000 || g >= 0x40000000) return 0;
    if (!Process::Read32(g + 0x10, obj) || obj < 0x08000000 || obj >= 0x40000000) return 0;
    return obj + kRewardIds;
}

// 水色で書いて、0x18（CTRPF の色を元に戻す）で閉じる。後ろの ")" は通常の色になる
std::string Cyan(const std::string &t) { return (Color(0x66, 0xD9, 0xFF) << t) + "\x18"; }
std::string Unset() { return Cyan("設定必要"); }

void SlotFunc(MenuEntry *e) {
    if (!IsSupportedBuild() || !e->IsActivated()) return;
    if (!CursorHooksInstalled()) InstallCursorHooks();   // 持ち物から選ぶ用（カーソルの記録）
    auto *a = reinterpret_cast<SlotArg *>(e->GetArg());
    if (!a->set) return;
    if (const u32 arr = RewardArray()) Process::Write32(arr + a->index * 4, a->id);
}

void SlotMenu(MenuEntry *e) {
    if (!IsSupportedBuild()) { MessageBox("非対応のバージョンです (Update版 code.bin 専用)")(); return; }
    auto *a = reinterpret_cast<SlotArg *>(e->GetArg());
    Keyboard kb(Utils::Format("報酬スロット%d に入れるアイテム", a->index + 1) +
                    (a->set ? "\n今: " + a->name : std::string()),
                {"ジャラ一覧から選ぶ", "持ち物から選ぶ"});
    const int c = kb.Open();
    if (c < 0) return;
    u32 id = 0;
    std::string name;
    if (c == 0) {
        const bool ok = PickJaraForReward(a->set ? a->id : 0, id, name);
        RestoreEditorMenuScreens();
        if (!ok) return;
    } else {
        u8 type = 0;
        if (!CursorJaraId(id, name, &type)) {
            MessageBox("持ち物のカーソルが分かりません。\n\n"
                       "この歯車をいったん閉じて、ゲームの持ち物（アイテム一覧）を開き、\n"
                       "入れたいもの（ジャラ・ドリンク・コロン・防具・頭・アクセ）に\nカーソルを合わせてから、\n"
                       "もう一度「持ち物から選ぶ」を選んでください。")();
            return;
        }
        if (type == 0x3C || type == 0x46) {   // 0x5E88EC: 報酬の処理が飛ばす種類
            MessageBox("消費アイテム・素材は、報酬の処理（0x5E88EC）で\n飛ばされるので入れられません。\n\n"
                       "ジャラ・ドリンク・コロン・防具・頭・アクセを選んでください。")();
            return;
        }
    }
    a->id = id;
    a->name = name;
    a->set = true;
    SetEntrySuffix(e, Cyan(name));
    SetGearConfigured(e);
}
} // namespace

void AddTreasureSlotEntries(CTRPluginFramework::MenuFolder *folder) {
    for (int i = 0; i < 4; ++i) {
        auto *a = new SlotArg{i};
        MenuEntry *e = AsGearCheck(new MenuEntry(Utils::Format("スロット%d", i + 1), SlotFunc, SlotMenu,
                                                 "お宝の報酬画面のスロットのアイテムを、選んだものにする。\n"
                                                 "歯車で選ぶ（ジャラ一覧 / 持ち物のカーソル）。ON の間有効"));
        e->SetArg(a);
        SetEntrySuffix(e, Unset());
        *folder += e;
    }
}

} // namespace SW
