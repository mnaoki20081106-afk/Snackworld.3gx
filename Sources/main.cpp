#include <3ds.h>

#include <CTRPluginFramework.hpp>

#include "Cheats.hpp"
#include "KeyboardSettings.hpp"
#include "EntityColor.hpp"
#include "PlayerModel.hpp"
#include "CtrpfData.hpp"
#include "ThemeColors.hpp"
#include "Game.hpp"
#include "Player.hpp"
#include "Updater.hpp"

// PLUGIN_VERSION ("v1.0.129") の数字を最初の画面のバージョン表示に使う
static constexpr int VerPart(const char *v, int idx)
{
    int part = 0, n = 0; bool in = false;
    for (; *v; ++v) {
        if (*v >= '0' && *v <= '9') { n = n * 10 + (*v - '0'); in = true; }
        else if (in) { if (part == idx) return n; ++part; n = 0; in = false; }
    }
    return (in && part == idx) ? n : 0;
}
#include "Editor.hpp"
#include "MenuStyle.hpp"
#include "DebugTools.hpp"

namespace CTRPluginFramework {
using namespace SW;

// This function is called before main and before the game starts
void PatchProcess(FwkSettings &settings) {}

// プロセス終了時
void OnProcessEvent(Process::Event event) {
    if (event == Process::Event::EXIT)
        Updater::Shutdown();
}

static MenuEntry *WithHotkeys(MenuEntry *entry, const std::vector<Hotkey> &hotkeys) {
    for (const Hotkey &hk : hotkeys)
        entry->Hotkeys += hk;
    return entry;
}

// 歯車（オプション）付きのエントリ。名前に今の設定を表示する
static MenuEntry *WithOption(MenuEntry *entry, const std::string &current) {
    SetEntrySuffix(entry, current);
    return entry;
}

// メニューの構成はユーザーが整理した AR の txt（00040000001C1800.txt）に合わせる。
// txt の「○○」と「○○ OFF」は1つの ON/OFF エントリにまとめ、×1/×2… のような選択肢は同じグループで1つだけ ON になる
static void InitMenu(PluginMenu &menu) {
    menu += CreateSearchField("チートを検索", "");

    // ===== 移動・映像 =====
    MenuFolder *move = new MenuFolder("移動・映像");
    *move += WithHotkeys(WithOption(new MenuEntry("座標移動＆ムーンジャンプ", CoordinateMove, CoordinateMoveMenu, "B+十字キーで移動、ZRで上昇、ZLで下降\n移動量は0.1〜100、小数も可"),
                                    "12.0・カメラ固定"),
                         {Hotkey(Key::B, "水平移動の修飾キー（＋十字キー）"), Hotkey(Key::ZR, "上昇"),
                          Hotkey(Key::ZL, "下降")});
    *move += new MenuEntry("タッチワープ", TouchWarp, "ダンジョンの中だけ。下画面の地図をタッチ");
    *move += WithOption(new MenuEntry("移動速度変更", MoveSpeed, MoveSpeedMenu, "0.1〜10、小数も可"), "×2.0");
    // 0x635938 で次の回避を出せるか調べ、出せなければ 0x635944 の bne で抜ける。その bne を消す
    *move += MakePatchEntry("回避連打可能", 0x00635944, {0xE320F000}, "街の中だけ");
    *move += new MenuEntry("空中歩行", AirWalk, "未検証");
    *move += new MenuEntry("低速落下", SlowFall);
    *move += new MenuEntry("壁貫通", WallThrough);
    *move += new MenuEntry("エンティティ貫通", EntityThrough);
    *move += MakeGameSpeedEntry();
    *move += MakeFpsEntry();
    MenuFolder *model = new MenuFolder("モデル");
    *model += MakePlayerModelEntry();
    *model += MakeEntityColorFolder();
    *model += MakeTerrainColorFolder();
    *move += model;
    MenuFolder *neta = new MenuFolder("ネタコード");
    *neta += new MenuEntry("視点切り替え", CameraSwitch);
    *neta += WithHotkeys(new MenuEntry("回転", Rotate, "Aを押している間だけ"), {Hotkey(Key::A, "回転")});
    *neta += new MenuEntry("上画面真っ黒", BlackTopScreen);
    *neta += new MenuEntry("下画面真っ黒", BlackBottomScreen);
    *neta += MakePatchEntry("モーション変更", 0x004390D4, {0x50000000});
    *neta += new MenuEntry("世界がバグる", WorldGlitch);
    *move += neta;
    menu += move;

    // ===== バトル・ミッション =====
    MenuFolder *battle = new MenuFolder("バトル・ミッション");

    MenuFolder *hp = new MenuFolder("HP・ダメージ");
    *hp += new MenuEntry("無敵（受けるダメージ0）", Invincible);
    *hp += new MenuEntry("死なない（HP1で耐える）", NoDeath);
    *hp += new MenuEntry("HP最大", InfiniteHp);
    *hp += new MenuEntry("HP吸収（与ダメの1/4回復）", HpDrain);
    *hp += new MenuEntry("HP0（自爆）", SelfDestruct);
    *hp += new MenuEntry("常に回避", AlwaysEvade);
    *hp += MakeHookEntry("全回避（ROM版）", 0x0048DC88,
                         {0xE3A00000, 0xE92D4002, 0xE5961004, 0xE3510003, 0xB3A00001, 0xE8BD8002});
    *hp += new MenuEntry("攻撃効かない", NoDamageTaken);
    *hp += MakePatchEntry("敵味方攻撃不可能", 0x004B7FA4, {0xECC19A06});
    *hp += new MenuEntry("コロン残り数MAX", InfiniteColon);
    *hp += new MenuEntry("ドリンク残り数MAX", InfiniteDrink);
    *hp += MakePatchEntry("コロンとドリンク使っても減らない", 0x004A44EC, {0xE1A00000});
    *battle += hp;

    MenuFolder *skill = new MenuFolder("攻撃");
    *skill += WithOption(new MenuEntry("即技発動", InstantSkill, InstantSkillMenu, "1〜30、小数も可"),
                         "×15");
    *skill += new MenuEntry("AXYボタン長押しで自動連打", AutoRapid);
    *skill += new MenuEntry("技クールタイム無し（技連射）", NoCooldown);
    *skill += MakePatchEntry("JP無限", 0x00490658, {0xE1A00000}, "JPが0になる前にON");
    *skill += new MenuEntry("無反動", NoRecoil);
    *skill += new MenuEntry("チャージ不要（溜め技が即最大）", NoCharge);
    *skill += new MenuEntry("ダメージ999999", OneHit);
    *skill += MakeHookEntry("三段攻撃ループ可能", 0x004E6874,
                            {0xE1A0000A, 0xE92D4002, 0xE5501180, 0xE2511003, 0x05401180, 0xE8BD8002});
    *skill += new MenuEntry("ジャラブレイクゲージMAX", MaxJaraBreak);
    *skill += new MenuEntry("必ずクリティカル", AlwaysCritical);
    *skill += new MenuEntry("通常攻撃斬撃になる", FlyingSlash, "剣だけ");
    *skill += new MenuEntry("伏魔御廚子（ネタ）", MalevolentShrine, "周りの敵を切り刻みます\n「通常攻撃斬撃になる」もONにする");
    *battle += skill;

    MenuFolder *boss = new MenuFolder("ボス");
    *boss += WithHotkeys(new MenuEntry("ボス座標移動", BossMove, "Cスティックで動かす"),
                         {Hotkey(Key::CStickUp, "奥へ動かす"), Hotkey(Key::CStickDown, "手前へ動かす"),
                          Hotkey(Key::CStickLeft, "左へ動かす"), Hotkey(Key::CStickRight, "右へ動かす")});
    *boss += new MenuEntry("ボス即死亡", nullptr, BossKill);
    *battle += boss;

    MenuFolder *bsnack = new MenuFolder("スナック");
    *bsnack += MakePatchEntry("スナック呼び出し無限", 0x004BA538, {0xE3A0044F, 0xEE000A10});
    *bsnack += MakePatchEntry("スナック呼び出し時間減らない", 0x004BA52C, {0x1A00002F});
    *bsnack += MakePatchEntry("呼び出し中スペシャル技無限", 0x004BA608, {0xE3A0044F, 0xEE000A10});
    *bsnack += new MenuEntry("味方にしたボスが技で戦う", BossAlly, "ステージに入る前にON");
    *bsnack += new MenuEntry("出現モンスター変更", nullptr, SpawnListMenu, "設定した後に湧く敵だけ");
    MenuFolder *shutter = new MenuFolder("シャッターチャンス関連");
    *shutter += new MenuEntry("シャッターチャンス確定", ShutterChanceSure, "ダンジョンに入る前にON");
    *shutter += new MenuEntry("ボス妖怪もシャッターチャンス", ShutterChanceBoss);
    *shutter += new MenuEntry("シャッターチャンス即成功", ShutterChanceInstant);
    *bsnack += shutter;
    MenuFolder *enemy = new MenuFolder("敵関連");
    *enemy += new MenuEntry("全ての敵が向かって来る", AllEnemiesAggro);
    *enemy += WithOption(new MenuEntry("敵モンスター全員に持たせる", EnemyCarry, EnemyCarryMenu, "ONの後に出た敵だけ"),
                            Cyan("宝箱"));
    *bsnack += enemy;
    *battle += bsnack;

    MenuFolder *mission = new MenuFolder("ミッション");
    *mission += new MenuEntry("ミッション強制クリア", MissionClear);
    *mission += new MenuEntry("ミッション強制失敗", MissionFail);
    *mission += MakeHookEntry("クエストクリア後即脱出", 0x004AB4B4, {0xE3A0C5F7, 0xE58DC008, 0xE12FFF1E});
    *mission += MakePatchEntry("ドレスコード無視", 0x0045D6A8, {0xE3B05000});
    *battle += mission;

    MenuFolder *map = new MenuFolder("地図関連コード");
    *map += new MenuEntry("地図全部表示", RevealMap);
    *map += new MenuEntry("宝箱全部表示", RevealChests);
    *map += new MenuEntry("罠全部表示", RevealTraps);
    *battle += map;

    MenuFolder *treasure = new MenuFolder("お宝ハック");
    *treasure += MakePatchEntry("お宝チラ見せ", 0x005EAB80, {0xE25A0001});
    AddTreasureSlotEntries(treasure);
    *battle += treasure;

    MenuFolder *drop = new MenuFolder("ドロップハック");
    *drop += WithOption(new MenuEntry("回避で宝箱生成", DodgeChest, DodgeChestMenu),
                            Cyan("宝箱"));
    *drop += new MenuEntry("回避でアイテムドロップ", DodgeItem);
    *battle += drop;

    MenuFolder *other = new MenuFolder("その他のバトルコード");
    *other += new MenuEntry("グレイトポイントMAX", MaxGreatPoint, "深淵ダンジョンだけ");
    *other += new MenuEntry("街ダンジョン化", TownDungeon, "先にセーブしておく。通信中は使えない");
    *battle += other;
    menu += battle;

    // ===== アイテム・スナック =====
    MenuFolder *bag = new MenuFolder("アイテム・スナック");
    *bag += sw::CreateEditorEntry();

    // ---- ジャラ ----
    MenuFolder *jara = new MenuFolder("ジャラ");
    *jara += sw::CreateBulkJaraEntry("全ジャラ変更", 0);
    *jara += sw::CreateBulkJaraEntry("全ジャラレベル変更", 1);
    *jara += sw::CreateBulkJaraEntry("全ジャラ技変更", 2);
    *jara += sw::CreateBulkJaraEntry("全ジャラブレイク変更", 3);
    *jara += sw::CreateBulkJaraEntry("全おまけパワー1変更", 4);
    *jara += sw::CreateBulkJaraEntry("全おまけパワー2変更", 5);
    MenuFolder *getJara = new MenuFolder("強制入手");
    *getJara += CreateGetJaraEntry();
    *getJara += CreateGetAllJaraEntry();
    *jara += getJara;
    *bag += jara;

    // ---- スナック ----
    MenuFolder *snack = new MenuFolder("スナック");
    *snack += new MenuEntry("全スナックステータス9999", nullptr, SnackStatusMenu, "0〜9999、整数のみ");
    *snack += sw::CreateBulkSnackEntry("全スナック変更", 0);
    *snack += sw::CreateBulkSnackEntry("全スナックキズナ変更", 1);
    *snack += new MenuEntry("フレン度MAX", MaxFriendship);
    *snack += new MenuEntry("ボススナックの大きさ補正", BossScaleFix, "聖王デミグラス・ヴァンパイア・\n地獄のジョーカーだけ");
    MenuFolder *getSnack = new MenuFolder("強制入手");
    *getSnack += CreateGetSnackEntry();
    *getSnack += CreateGetAllSnackEntry();
    *snack += getSnack;
    *bag += snack;

    // ---- ファッション ----
    MenuFolder *wear = new MenuFolder("ファッション");
    *wear += sw::CreateBulkFashionLevelEntry();
    MenuFolder *getWear = new MenuFolder("強制入手");
    *getWear += CreateGetFashionEntry();
    *getWear += CreateGetAllFashionEntry();
    *wear += getWear;
    *bag += wear;

    // ---- アイテム ----
    MenuFolder *item = new MenuFolder("アイテム");
    AddItemEntries(item);
    *bag += item;
    menu += bag;

    // ===== プレイヤー =====
    menu += CreatePlayerFolder();

    // ===== その他 =====
    MenuFolder *misc = new MenuFolder("その他");
    *misc += MakeHookEntry("会話メッセージ高速化", 0x0024FF94, {0xE3A02001, 0xE5C52087, 0xE12FFF1E});
    *misc += MakePatchEntry("クラフトスピード高速化", 0x0051B50C, {0xE3A000FF});
    *misc += MakePatchEntry("全ての衣装を作れる", 0x005876E4, {0xE1A00000});
    *misc += MakeHookEntry("もちものでみためチェンジ", 0x003FC804, {0xE3A00C08, 0xE280000D, 0xE58D0000, 0xE12FFF1E});
    *misc += MakePatchEntry("朝6時まで待たずにイベント復活", 0x00642BEC, {0xE3A00001}, "建物に出入りすると復活");
    *misc += MakeFairyponEntry();
    menu += misc;

    // ===== 設定（いちばん下） =====
    // ---- 解析（アドレス監視・BP・WP・電卓）。設定のすぐ上 ----
    MenuFolder *debug = new MenuFolder("解析");
    *debug += new MenuEntry("アドレス監視", nullptr, dbg::AddressMonitorMenu);
    *debug += new MenuEntry("ブレークポイント管理", nullptr, dbg::BreakpointMenu);
    *debug += new MenuEntry("ウォッチポイント管理", nullptr, dbg::WatchpointMenu, "同時に2つまで");
    *debug += new MenuEntry("電卓", nullptr, dbg::CalculatorMenu);
    menu += debug;

    MenuFolder *settings = new MenuFolder("設定");
    MenuEntry *bossKeep = new MenuEntry("ボス技・ボススナック保存", nullptr, BossKeep);
    *settings += bossKeep;
    *settings += new MenuEntry("3gxを更新", nullptr, Updater::Run,
                               std::string("今のバージョン: ") + PLUGIN_VERSION);
    *settings += MakeKeyboardFolder();
    *settings += MakeThemeFolder();       // 必ず最後に作る（CtrpfData の「並びの指紋」に入れていないため）
    menu += settings;
    menu.Callback(BossKillTick);
    menu.Callback(StorySkipTick);
    menu.Callback(TownDungeonTick);
    BossKeepInit(bossKeep);   // エントリの Enable は使わない（CTRPFData.bin の ON 保存に載せない）
}

int main(void) {
    CtrpfData::InstallAbortGuard();   // abort したら CTRPFData.bin の「前回 ON」を消して abort_log.txt を書く
    LoadThemeColors();                // CTRPF の色とフォルダの色
    PluginMenu *menu = new PluginMenu("Snack World", VerPart(PLUGIN_VERSION, 0), VerPart(PLUGIN_VERSION, 1), VerPart(PLUGIN_VERSION, 2),
                                      std::string("スナックワールド (JP) 更新データ v5 用\nバージョン: ") + PLUGIN_VERSION +
                                          "\nhttps://github.com/mnaoki20081106-afk/Snackworld.3gx");
    menu->SynchronizeWithFrame(true);
    menu->OnNewFrame = [](Time) { ThemeTick(); EntityColorTick(); };
    menu->ShowWelcomeMessage(false);

    if (!IsSupportedBuild())
        OSD::Notify("Unsupported game version (update data v5 required)", Color::Red); // OSD は日本語が化けるので英字

    InitMenu(*menu);
    dbg::AddressMonitorInit();
    dbg::WatchpointInit();
    dbg::BreakpointInit(*menu);
    CtrpfData::ForgetIfMenuChanged(*menu);   // 並びが変わったら「前回 ON / お気に入り / エントリのホットキー」を捨てる
    Process::SetProcessEventCallback(OnProcessEvent);

    menu->Run();
    delete menu;
    return 0;
}
} // namespace CTRPluginFramework
