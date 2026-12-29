#include "PlayerModel.hpp"
#include "Cheats.hpp"
#include "Game.hpp"
#include "SnackEditor.hpp"
#include "Editor.hpp"
#include "MenuStyle.hpp"

// 主人公モデル変更: キャラを作る 0x65D1E4 の入口の 2 命令を ldr pc,[pc,#-4] + 番地 に替えて通る。中継の場所は使わない。
// 作る要求の種別 1（ハンドルから部品を組み立てる）を、ゲームにもある種別 5（CHARA_BASE の ID で 1 体のモデル）に替える
namespace {
volatile u32 sModelBase = 0;     // 入れる CHARA_BASE の ID。0 = 変えない
u32 sPutBase = 0;                // キャラの記録 +0x40 に最後に入れた物
u32 sOrigBase = 0;               // その前の値（戻す時に使う）

inline u32 &W(u32 a) { return *reinterpret_cast<u32 *>(a); }
inline u8 &B(u32 a) { return *reinterpret_cast<u8 *>(a); }
}

// フックの入口。r1 = 作る要求、lr = 呼んだ所、r4 = ダンジョンではキャラの記録（PlayerModel.s にすると .o の名前がぶつかるので、ここに書く）
extern "C" __attribute__((naked, target("arm"))) void sw_player_model(void) {
    __asm__(
        "push {r0-r3,r12,lr}\n"
        "mov r0,r1\n"
        "mov r1,lr\n"
        "mov r2,r4\n"
        "bl sw_player_model_swap\n"
        "pop {r0-r3,r12,lr}\n"
        "push {r0,r1,r2,r4-r11,lr}\n"      // 元の 2 命令
        "sub sp,sp,#0x20c0\n"
        "ldr pc,=0x65d1ec\n"
        ".ltorg\n");
}

// ゲームのスレッドで走る。libc は使わない
extern "C" void sw_player_model_swap(u32 req, u32 from, u32 rec) {
    const bool town = from == 0x006620AC, dungeon = from == 0x00503ED4;
    if ((!town && !dungeon) || B(req) != 1 || W(0x00804CD8) == 0) return;
    const u32 mine = reinterpret_cast<u32 (*)(u32, u32, u32)>(0x003DEB18)(0, 0, 0);   // 自分のハンドル
    if (mine == 0 || W(req + 0xCE8) != mine) return;
    u32 base = sModelBase, info = 0;
    if (base != 0) {
        info = reinterpret_cast<u32 (*)(u32)>(0x0045ED60)(base);                      // CHARA_BASE。無ければ変えない
        if (info == 0) base = 0;
    }
    if (dungeon) {               // +0x40 から戦闘のモーション（p20・p26）を読むので、モデルと揃える
        u32 &now = W(rec + 0x40);
        if (sPutBase == 0 || now != sPutBase) sOrigBase = now;
        if (base != 0) now = sPutBase = base;
        else if (sPutBase != 0 && now == sPutBase) now = sOrigBase;
    }
    if (base == 0) return;
    B(req) = 5;
    W(req + 0xCE8) = base;
    const u32 kind = (W(info + 0xC) & 0x3FFFFFFF) >> 24;
    const bool face = kind != 3 && kind != 4;       // ゲームの種別 5 と同じ決め方（0x503E84）
    W(req + 0xCE0) = face ? base : 0;
    B(req + 0xCE4) = face;
    B(req + 0xCDC) = 0;          // 部品の数
    B(req + 0xCDD) = 0;
}

namespace SW {
using namespace CTRPluginFramework;

static u32 sPick = 0, sPickBase = 0;

static bool Install() {
    constexpr u32 kSite = 0x0065D1E4, kOrig0 = 0xE92D4FF7, kOrig1 = 0xE24DDD83, kJump = 0xE51FF004;
    static bool done = false;
    if (done) return true;
    u32 a = 0, b = 0;
    if (!IsSupportedBuild() || !Process::Read32(kSite, a) || !Process::Read32(kSite + 4, b) || a != kOrig0 || b != kOrig1) return false;
    Process::Patch(kSite + 4, reinterpret_cast<u32>(&sw_player_model));
    Process::Patch(kSite, kJump);
    return done = true;          // OFF でも残す（ダンジョンの記録 +0x40 を次に作る時に戻すため）
}

static std::string Label(const std::string &name) { return "主人公モデル変更（" + Cyan(name) + "）"; }

static bool Choose(MenuEntry *entry) {
    u32 table = 0;
    if (!Process::Read32(0x00804D78, table) || table == 0) {
        MessageBox("セーブを読み込んでから使ってください")();
        return false;
    }
    u32 id = sPick;
    std::string name;
    const bool ok = sw::PickSnackForGet(sPick, id, name, true);
    sw::RestoreEditorMenuScreens();
    if (!ok) return false;
    const u32 rec = reinterpret_cast<u32 (*)(u32)>(0x003DCE6C)(id);   // CHARA_PARAM。+4 = CHARA_BASE の ID
    const u32 base = rec != 0 ? W(rec + 4) : 0;
    if (base == 0) {
        MessageBox(name + "\nは、ゲームのデータに無いので使えません")();
        return false;
    }
    if (!Install()) {            // メニューを開いてゲームが止まっている間に入れる（2 語を書く途中で通られないように）
        MessageBox("ゲームの更新データが違うか、ほかのプラグインが同じ所を使っています")();
        return false;
    }
    sPick = id;
    sPickBase = base;
    entry->Name() = Label(name);
    SetGearConfigured(entry);
    return true;
}

static void PlayerModel(MenuEntry *entry) {
    if (!entry->IsActivated()) {
        sModelBase = 0;
        return;
    }
    if (sPickBase == 0) {
        entry->Disable();
        return;
    }
    sModelBase = sPickBase;
}

static void PlayerModelMenu(MenuEntry *entry) {
    if (!IsSupportedBuild()) {
        MessageBox("非対応のバージョンです (Update版 code.bin 専用)")();
        return;
    }
    Choose(entry);
}

MenuEntry *MakePlayerModelEntry() {
    return AsGearCheck(new MenuEntry(Label("設定必要"), PlayerModel, PlayerModelMenu,
                                     "主人公を、設定で選んだスナックの見た目にする。\n"
                                     "変わるのは、次にマップを移動した時か出撃した時。\n"
                                     "OFFにした時も、次の移動で元に戻る。\n"
                                     "武器の位置や技の動きは、おかしくなることがある"));
}
}
