// C++ / Editor.cpp / CTRPF 3gx / Snack World Update build
#include "Editor.hpp"
#include "JaraData.hpp"
#include "JaraEditor.hpp"
#include "SnackEditor.hpp"
#include "SwGame.hpp"
#include "SwHook.hpp"

using namespace CTRPluginFramework;

namespace sw {

namespace {

void OpenForCursor()
{
    if (!IsSupportedBuild()) { MessageBox("非対応のバージョンです (Update版 code.bin 専用)")(); return; }
    CursorTarget ct;
    if (ReadCursorTarget(ct)) {
        // the category in the handle decides which editor opens
        if (ct.Category() == inv::CatJara && OpenJaraEditorAt(ct)) return;
        if (ct.Category() == snack::Category && OpenSnackEditorAt(ct)) return;
    }
    OSD::Notify("Put the cursor on a jara or a snack first"); // OSD は日本語が化けるので英字
}

} // namespace

void EditorEntry(MenuEntry *entry)
{
    if (!CursorHooksInstalled()) InstallCursorHooks();
    if (entry->Hotkeys[0].IsPressed()) OpenForCursor();
}

MenuEntry *CreateEditorEntry()
{
    MenuEntry *e = new MenuEntry("ジャラ / スナックエディター", EditorEntry,
        "Hotkey で、カーソルが合っているものを開きます。\n"
        "・アイテムリストのジャラ欄 / ジャラホルダー → ジャラエディター\n"
        "・スナック一覧 → スナックエディター\n"
        "それ以外の画面では開きません。\n表データ: /luma/plugins/00040000001C1800/jara/");
    e->Hotkeys += Hotkey(Key::L | Key::Y, "エディターを開く");
    return e;
}

// ---------------------------------------------------------------------------
// Snackworld.3gx のメニュー用: ジャラ / スナックを別々のエントリにする（同じホットキー L + Y）
// ---------------------------------------------------------------------------
namespace {
MenuEntry *sJaraEntry  = nullptr;
MenuEntry *sSnackEntry = nullptr;

void SplitEntry(MenuEntry *entry, bool forJara)
{
    if (!CursorHooksInstalled()) InstallCursorHooks();
    if (!entry->Hotkeys[0].IsPressed()) return;
    if (!IsSupportedBuild()) { MessageBox("非対応のバージョンです (Update版 code.bin 専用)")(); return; }

    MenuEntry *other = forJara ? sSnackEntry : sJaraEntry;
    bool otherOn = other != nullptr && other->IsActivated();

    CursorTarget ct;
    if (ReadCursorTarget(ct)) {
        if (forJara && ct.Category() == inv::CatJara && OpenJaraEditorAt(ct)) return;
        if (!forJara && ct.Category() == snack::Category && OpenSnackEditorAt(ct)) return;
        // もう片方のエディターが開く物なら、そっちに任せる
        if (otherOn && ct.Category() == (forJara ? snack::Category : inv::CatJara)) return;
    }
    // カーソルの物が分からない画面（アイテムリスト等）: 所持一覧から選ぶ。両方 ON のときはジャラ側が担当
    if (!forJara && otherOn) return;
    OSD::Notify("Cursor not found: " + CursorDebugLine());   // OSD は日本語が化けるので英字。報告用の値
    if (!g_openWhy.empty()) { OSD::Notify("Open refused: " + g_openWhy); g_openWhy.clear(); }
    bool jara = forJara;
    if (otherOn) {   // 両方 ON: どちらの一覧か選ぶ
        Keyboard kb("カーソルの物が分かりませんでした。\n所持一覧から選びます。", { "ジャラ", "スナック" });
        const int r = kb.Open();
        if (r < 0) return;
        jara = r == 0;
    }
    if (jara) OpenJaraEditorFromList();
    else OpenSnackEditorFromList();
}

void JaraEditorEntry(MenuEntry *entry)  { SplitEntry(entry, true); }
void SnackEditorEntry(MenuEntry *entry) { SplitEntry(entry, false); }
} // namespace

MenuEntry *CreateJaraEditorEntry()
{
    sJaraEntry = new MenuEntry("Jara Editor", JaraEditorEntry,
        "ON にして、L + Y でカーソルが合っているジャラを開きます。\n"
        "・アイテムリストのジャラ欄\n・ジャラホルダー\n"
        "表データ: /luma/plugins/00040000001C1800/jara/（「3gxを更新」で取得）");
    sJaraEntry->Hotkeys += Hotkey(Key::L | Key::Y, "ジャラエディターを開く");
    return sJaraEntry;
}

MenuEntry *CreateSnackEditorEntry()
{
    sSnackEntry = new MenuEntry("Snack Editor", SnackEditorEntry,
        "ON にして、L + Y でカーソルが合っているスナックを開きます。\n"
        "・スナック一覧\n・おともスナック / ポケットスナック\n"
        "表データ: /luma/plugins/00040000001C1800/jara/（「3gxを更新」で取得）");
    sSnackEntry->Hotkeys += Hotkey(Key::L | Key::Y, "スナックエディターを開く");
    return sSnackEntry;
}

} // namespace sw
