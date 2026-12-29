// C++ / Editor.cpp / CTRPF 3gx / Snack World Update build
#include "Editor.hpp"
#include "JaraData.hpp"
#include "FashionEditor.hpp"
#include "JaraEditor.hpp"
#include "SnackEditor.hpp"
#include "SwGame.hpp"
#include "SwHook.hpp"
#include "CTRPluginFrameworkImpl/System/Screen.hpp"

using namespace CTRPluginFramework;

namespace sw {

namespace {
// カーソルの物を、種類に合うエディターで開く。開けなければ false
bool OpenForCursor()
{
    CursorTarget wear;
    if (ReadFashionTarget(wear) && OpenFashionEditorAt(wear)) return true;
    // 最後に動いた所（一覧のフック / ホルダー / おとも）から順に試す。開けなければ次へ
    for (const CursorTarget &ct : ReadCursorTargets()) {
        if (ct.Category() == inv::CatJara && OpenJaraEditorAt(ct)) return true;
        if (ct.Category() == snack::Category && OpenSnackEditorAt(ct)) return true;
    }
    return false;
}

void EditorEntry(MenuEntry *entry)
{
    if (!CursorHooksInstalled()) InstallCursorHooks();
    InstallHeaderHook();
    PollCursorSources();
    if (!entry->Hotkeys[0].IsPressed()) return;
    if (!IsSupportedBuild()) { MessageBox("非対応のバージョンです (Update版 code.bin 専用)")(); return; }
    if (OpenForCursor()) return;

    OSD::Notify("Cursor not found: " + CursorDebugLine());   // OSD は日本語が化けるので英字。報告用の値
    if (!g_openWhy.empty()) { OSD::Notify("Open refused: " + g_openWhy); g_openWhy.clear(); }
    switch (Keyboard("カーソルの物が分かりませんでした。\n所持一覧から選びます。", { "ジャラ", "スナック", "ファッション" }).Open()) {
        case 0: OpenJaraEditorFromList(); break;
        case 1: OpenSnackEditorFromList(); break;
        case 2: OpenFashionEditorFromList(); break;
        default: break;                                       // B で閉じた
    }
}
} // namespace

MenuEntry *CreateEditorEntry()
{
    MenuEntry *e = new MenuEntry("エディター", EditorEntry,
        "ONにして、ZR + ZL でカーソルの物を\n開きます。キーは変えられます。\n"
        "・ジャラ（アイテム一覧、ホルダー）\n"
        "・スナック（一覧、おとも、ポケット）\n"
        "・服（アイテム一覧、ファッション）\n"
        "分からない時は、所持一覧から選べます。\n"
        "データは「3gxを更新」で入ります。");
    e->Hotkeys += Hotkey(Key::ZR | Key::ZL, "エディターを開く");
    return e;
}

// ---------------------------------------------------------------------------
// 一括変更エントリ: ⚙️（メニュー関数）。メニューの中で実行する。
// エディターの画面は全面に描くので、終わったら CTRPF の画面を一時停止時と同じ状態（ゲーム画面を暗くしたもの）に
// 取り直す（ScreenImpl::Acquire）。こうしないとメニューの窓の外に絵が残る。
// ---------------------------------------------------------------------------
namespace {
void RestoreMenuScreens()
{
    if (ScreenImpl::Top) ScreenImpl::Top->Acquire(true);
    if (ScreenImpl::Bottom) ScreenImpl::Bottom->Acquire(true);
}
void BulkJaraMenu(MenuEntry *e)
{
    if (!IsSupportedBuild()) { MessageBox("非対応のバージョンです (Update版 code.bin 専用)")(); return; }
    BulkJara(static_cast<JaraBulk>(reinterpret_cast<uintptr_t>(e->GetArg())));
    RestoreMenuScreens();
}
void BulkSnackMenu(MenuEntry *e)
{
    if (!IsSupportedBuild()) { MessageBox("非対応のバージョンです (Update版 code.bin 専用)")(); return; }
    BulkSnack(static_cast<SnackBulk>(reinterpret_cast<uintptr_t>(e->GetArg())));
    RestoreMenuScreens();
}
void BulkFashionMenu(MenuEntry *)
{
    if (!IsSupportedBuild()) { MessageBox("非対応のバージョンです (Update版 code.bin 専用)")(); return; }
    BulkFashionLevel();
}
} // namespace

MenuEntry *CreateBulkFashionLevelEntry()
{
    return new MenuEntry("全ぼうぐレベル変更", nullptr, BulkFashionMenu,
        "持っている防具全部のレベルを\n1〜5で選んで変えます。\n"
        "あたま・からだ・アクセサリーが対象です。\n"
        "下げた時、使えなくなる色は\n最初の色に戻ります。");
}

void RestoreEditorMenuScreens() { RestoreMenuScreens(); }

MenuEntry *CreateBulkJaraEntry(const std::string &name, int field)
{
    MenuEntry *e = new MenuEntry(name, nullptr, BulkJaraMenu,
        "A（⚙️）で実行: 変更先を選ぶ → 確認 → 所持ジャラ（武器）全部に書き込み。ドリンク・コロンは対象外。");
    e->SetArg(reinterpret_cast<void *>(static_cast<uintptr_t>(field)));
    return e;
}

MenuEntry *CreateBulkSnackEntry(const std::string &name, int field)
{
    MenuEntry *e = new MenuEntry(name, nullptr, BulkSnackMenu,
        "A（⚙️）で実行: 変更先を選ぶ → 確認 → 所持スナック全部に書き込み。");
    e->SetArg(reinterpret_cast<void *>(static_cast<uintptr_t>(field)));
    return e;
}

} // namespace sw
