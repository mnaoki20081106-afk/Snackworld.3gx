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
MenuEntry *sFashionEntry = nullptr;

bool IsOn(MenuEntry *e) { return e != nullptr && e->IsActivated(); }

u32 sSharedKeys = 0;   // 最後に合わせた共通ホットキー

void SplitEntry(MenuEntry *entry, bool forJara)
{
    SyncEditorHotkeys();
    if (!CursorHooksInstalled()) InstallCursorHooks();
    MenuEntry *other = forJara ? sSnackEntry : sJaraEntry;
    bool otherOn = other != nullptr && other->IsActivated();
    if (forJara || !otherOn) PollCursorSources();          // 両方 ON のときはジャラ側だけが数える（1 フレーム 1 回）
    if (!entry->Hotkeys[0].IsPressed()) return;
    if (!IsSupportedBuild()) { MessageBox("非対応のバージョンです (Update版 code.bin 専用)")(); return; }

    CursorTarget wear;
    if (IsOn(sFashionEntry) && ReadFashionTarget(wear)) return;   // カーソルは防具: Fashion Editor に任せる

    // 最後に動いた所（一覧のフック / ホルダー / おとも）から順に試す。開けなければ次へ
    const std::vector<CursorTarget> targets = ReadCursorTargets();
    for (const CursorTarget &ct : targets) {
        if (forJara && ct.Category() == inv::CatJara && OpenJaraEditorAt(ct)) return;
        if (!forJara && ct.Category() == snack::Category && OpenSnackEditorAt(ct)) return;
    }
    // いちばん新しいものがもう片方のエディターの物なら、そっちに任せる
    if (otherOn && !targets.empty() && targets[0].Category() == (forJara ? snack::Category : inv::CatJara)) return;
    // カーソルの物が分からない画面（アイテムリスト等）: 所持一覧から選ぶ。両方 ON のときはジャラ側が担当
    if (!forJara && otherOn) return;
    OSD::Notify("Cursor not found: " + CursorDebugLine());   // OSD は日本語が化けるので英字。報告用の値
    if (!g_openWhy.empty()) { OSD::Notify("Open refused: " + g_openWhy); g_openWhy.clear(); }
    bool jara = forJara;
    const bool fashionOn = IsOn(sFashionEntry);
    if (otherOn || fashionOn) {   // 2 つ以上 ON: どの一覧か選ぶ
        std::vector<std::string> names;
        if (forJara || otherOn) names.push_back("ジャラ");
        if (!forJara || otherOn) names.push_back("スナック");
        if (fashionOn) names.push_back("ファッション");
        Keyboard kb("カーソルの物が分かりませんでした。\n所持一覧から選びます。", names);
        const int r = kb.Open();
        if (r < 0) return;
        if (names[r] == "ファッション") { OpenFashionEditorFromList(); return; }
        jara = names[r] == "ジャラ";
    }
    if (jara) OpenJaraEditorFromList();
    else OpenSnackEditorFromList();
}

void JaraEditorEntry(MenuEntry *entry)  { SplitEntry(entry, true); }

void SnackEditorEntry(MenuEntry *entry) { SplitEntry(entry, false); }

void FashionEditorEntry(MenuEntry *entry)
{
    SyncEditorHotkeys();
    if (!CursorHooksInstalled()) InstallCursorHooks();
    InstallHeaderHook();
    const bool others = IsOn(sJaraEntry) || IsOn(sSnackEntry);
    if (!others) PollCursorSources();                       // ほかが ON なら、そちらが数えている
    if (!entry->Hotkeys[0].IsPressed()) return;
    if (!IsSupportedBuild()) { MessageBox("非対応のバージョンです (Update版 code.bin 専用)")(); return; }
    CursorTarget ct;
    if (ReadFashionTarget(ct) && OpenFashionEditorAt(ct)) return;
    if (others) return;                                     // 防具でなければ、ジャラ / スナック側が担当
    OpenFashionEditorFromList();
}
} // namespace

// ジャラ / スナック / Fashion Editor のホットキーは 1 つの設定: どれかを変えたらほかも同じキーにする。
// どちらが開くかは、カーソルが合っている物（＝表示中の画面）で決まる
void SyncEditorHotkeys()
{
    MenuEntry *const all[] = { sJaraEntry, sSnackEntry, sFashionEntry };
    u32 now = sSharedKeys;
    for (MenuEntry *e : all) {
        if (e == nullptr) return;
        const u32 k = e->Hotkeys[0].GetKeys();
        if (now == sSharedKeys && k != sSharedKeys) now = k;   // 変わった方に合わせる
    }
    for (MenuEntry *e : all)
        if (e->Hotkeys[0].GetKeys() != now) e->Hotkeys[0] = now;
    sSharedKeys = now;
}

MenuEntry *CreateJaraEditorEntry()
{
    sJaraEntry = new MenuEntry("Jara Editor", JaraEditorEntry,
        "ON にして、L + Y でカーソルが合っているジャラを開きます。\n"
        "ホットキーはスナックエディターと共通（どちらかで変えると両方変わる）。\n"
        "・アイテムリストのジャラ欄\n・ジャラホルダー\n"
        "表データ: /luma/plugins/00040000001C1800/jara/（「3gxを更新」で取得）");
    sJaraEntry->Hotkeys += Hotkey(Key::L | Key::Y, "エディターを開く（ジャラ / スナック共通）");
    return sJaraEntry;
}

MenuEntry *CreateFashionEditorEntry()
{
    sFashionEntry = new MenuEntry("Fashion Editor", FashionEditorEntry,
        "ON にして、L + Y でカーソルが合っている\nあたま・からだ・アクセサリーを開きます。\n"
        "種類・レベル・テーマカラーを変えます。\n"
        "ホットキーはほかのエディターと共通。\n"
        "・アイテム一覧\n・ファッションの画面\n"
        "データは「3gxを更新」で入ります。");
    sFashionEntry->Hotkeys += Hotkey(Key::L | Key::Y, "エディターを開く（ジャラ / スナックと共通）");
    return sFashionEntry;
}

MenuEntry *CreateSnackEditorEntry()
{
    sSnackEntry = new MenuEntry("Snack Editor", SnackEditorEntry,
        "ON にして、L + Y でカーソルが合っているスナックを開きます。\n"
        "ホットキーはジャラエディターと共通（どちらかで変えると両方変わる）。\n"
        "・スナック一覧\n・おともスナック / ポケットスナック\n"
        "表データ: /luma/plugins/00040000001C1800/jara/（「3gxを更新」で取得）");
    sSnackEntry->Hotkeys += Hotkey(Key::L | Key::Y, "エディターを開く（ジャラ / スナック共通）");
    sSharedKeys = Key::L | Key::Y;
    return sSnackEntry;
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
