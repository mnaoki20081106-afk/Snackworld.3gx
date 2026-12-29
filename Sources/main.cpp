#include <3ds.h>

#include <CTRPluginFramework.hpp>

#include "Cheats.hpp"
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
extern bool (*JpFlickTapCycle)(void);   // ctrpf/source/JpKeyboard.cpp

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
    menu += CreateSearchField("チートを検索", "名前の一部を打つと、下の一覧が合うチートだけになる。\n"
                                              "かなのままでも漢字の名前が見つかる（たからばこ → 宝箱）。\n"
                                              "十字キーの上下で選び、A でそのまま使える");

    // ===== 移動・映像 =====
    MenuFolder *move = new MenuFolder("移動・映像");
    *move += WithHotkeys(WithOption(new MenuEntry("座標移動＆ムーンジャンプ", CoordinateMove, CoordinateMoveMenu,
                                                  "B+十字キーでカメラの向きに合わせて移動、ZRで上昇、ZLで下降。移動量12.0\n"
                                                  "上昇・下降中はスライドパッドでも動ける。B を押している間、十字キーでカメラは動かない\n"
                                                  "動かしている間はカメラを固定（歯車で切り替え、既定は固定あり）\n"
                                                  "キーはHotkeysから、移動量・カメラ固定は歯車から変更"),
                                    "12.0・カメラ固定"),
                         {Hotkey(Key::B, "水平移動の修飾キー（＋十字キー）"), Hotkey(Key::ZR, "上昇"),
                          Hotkey(Key::ZL, "下降")});
    *move += new MenuEntry("タッチワープ", TouchWarp,
                           "ダンジョンで、下画面の地図をタッチした場所の床に、指を離すとワープする。\n"
                           "床がない場所は、今と同じ高さになる。");
    *move += WithOption(new MenuEntry("移動速度変更", MoveSpeed, MoveSpeedMenu, "OFFで元に戻す。倍率は歯車から"), "×2.0");
    // 0x635938 で次の回避を出せるか調べ、出せなければ 0x635944 の bne で抜ける。その bne を消す
    *move += MakePatchEntry("回避連打可能", 0x00635944, {0xE320F000}, "回避のモーションの途中でも、次の回避を出せる。OFFで元に戻す");
    *move += new MenuEntry("空中歩行", AirWalk, "未検証");
    *move += new MenuEntry("低速落下", SlowFall);
    *move += new MenuEntry("壁貫通", WallThrough, "OFFで元に戻す");
    *move += new MenuEntry("エンティティ貫通", EntityThrough,
                           "町の人や敵に当たらず、すり抜けて歩ける。\nOFFで元に戻す");
    *move += MakeGameSpeedEntry();
    *move += MakeFpsEntry();
    MenuFolder *neta = new MenuFolder("ネタコード");
    *neta += new MenuEntry("視点切り替え", CameraSwitch, "OFFで元に戻す");
    *neta += WithHotkeys(new MenuEntry("回転", Rotate, "Aを押している間、向きが回る"), {Hotkey(Key::A, "回転")});
    *neta += new MenuEntry("上画面真っ黒", BlackTopScreen);
    *neta += new MenuEntry("下画面真っ黒", BlackBottomScreen);
    *neta += MakePatchEntry("モーション変更", 0x004390D4, {0x50000000}, "移動量がでかくなります。OFFで元に戻す");
    *neta += new MenuEntry("世界がバグる", WorldGlitch, "OFFで元に戻す");
    *move += neta;
    menu += move;

    // ===== バトル・ミッション =====
    MenuFolder *battle = new MenuFolder("バトル・ミッション");

    MenuFolder *hp = new MenuFolder("HP・ダメージ");
    *hp += new MenuEntry("無敵（受けるダメージ0）", Invincible, "自分だけ");
    *hp += new MenuEntry("死なない（HP1で耐える）", NoDeath, "自分だけ");
    *hp += new MenuEntry("HP最大", InfiniteHp, "最大HPを現在HPに毎フレーム書き戻す");
    *hp += new MenuEntry("HP吸収（与ダメの1/4回復）", HpDrain, "自分の攻撃だけ");
    *hp += new MenuEntry("HP0（自爆）", SelfDestruct, "一度だけ実行");
    *hp += new MenuEntry("常に回避", AlwaysEvade);
    *hp += MakeHookEntry("全回避（ROM版）", 0x0048DC88,
                         {0xE3A00000, 0xE92D4002, 0xE5961004, 0xE3510003, 0xB3A00001, 0xE8BD8002});
    *hp += new MenuEntry("攻撃効かない", NoDamageTaken, "すり抜けます");
    *hp += MakePatchEntry("敵味方攻撃不可能", 0x004B7FA4, {0xECC19A06});
    *hp += new MenuEntry("コロン残り数MAX", InfiniteColon, "常に最大数に書き戻す");
    *hp += new MenuEntry("ドリンク残り数MAX", InfiniteDrink, "常に最大数に書き戻す");
    *hp += MakePatchEntry("コロンとドリンク使っても減らない", 0x004A44EC, {0xE1A00000},
                          "コロン・ドリンクを使っても数がそのまま（0x4A44EC の -1 を消す）");
    *battle += hp;

    MenuFolder *skill = new MenuFolder("攻撃");
    *skill += WithOption(new MenuEntry("即技発動", InstantSkill, InstantSkillMenu,
                                       "自分の技だけ。攻撃判定を即出し、モーションを最初から最後まで速くする。\n"
                                       "斬撃・ビームは通常の速さと長さ。倍率は歯車から（標準15）"),
                         "×15");
    *skill += new MenuEntry("AXYボタン長押しで自動連打", AutoRapid, "ボタンを押しっぱなしで技を連打する");
    *skill += new MenuEntry("技クールタイム無し（技連射）", NoCooldown, "技ゲージも減らない");
    *skill += MakePatchEntry("JP無限", 0x00490658, {0xE1A00000},
                             "技を使っても当たってもジャラパワーが減らない（0x490658 の引き算を消す）。\n"
                             "すでに0になったジャラは戻らない");
    *skill += new MenuEntry("無反動", NoRecoil,
                            "自分の攻撃時のモーション（反動）を消す。\n"
                            "注意: 攻撃のエフェクトはモーションから出ているので、エフェクトも出なくなる");
    *skill += new MenuEntry("チャージ不要（溜め技が即最大）", NoCharge);
    *skill += new MenuEntry("ダメージ999999", OneHit, "自分の攻撃だけ999999ダメージ");
    *skill += MakeHookEntry("三段攻撃ループ可能", 0x004E6874,
                            {0xE1A0000A, 0xE92D4002, 0xE5501180, 0xE2511003, 0x05401180, 0xE8BD8002});
    *skill += new MenuEntry("ジャラブレイクゲージMAX", MaxJaraBreak);
    *skill += new MenuEntry("必ずクリティカル", AlwaysCritical, "自分の攻撃だけ");
    *skill += new MenuEntry("通常攻撃斬撃になる", FlyingSlash,
                            "剣の3段攻撃で斬撃が出るようになります。\n"
                            "ダンジョンに入った直後と持ち替えた直後は、斬撃が見えるまで約2秒かかる");
    *skill += new MenuEntry("伏魔御廚子（ネタ）", MalevolentShrine,
                            "「通常攻撃斬撃になる」も一緒にONにしてください。周りの敵を切り刻みます。");
    *battle += skill;

    MenuFolder *boss = new MenuFolder("ボス");
    *boss += WithHotkeys(new MenuEntry("ボス座標移動", BossMove,
                                       "Cスティックでボスを動かす。ボスがいなければ最大HPが一番大きい敵。\n"
                                       "キーはHotkeysから変更"),
                         {Hotkey(Key::CStickUp, "奥へ動かす"), Hotkey(Key::CStickDown, "手前へ動かす"),
                          Hotkey(Key::CStickLeft, "左へ動かす"), Hotkey(Key::CStickRight, "右へ動かす")});
    *boss += new MenuEntry("ボス即死亡", nullptr, BossKill,
                           "戦闘中にA（⚙️）で実行。メニューを閉じると倒す。もう一度押すと中止。\n"
                           "ボスがいなければ最大HPが一番大きい敵");
    *battle += boss;

    MenuFolder *bsnack = new MenuFolder("スナック");
    *bsnack += MakePatchEntry("スナック呼び出し無限", 0x004BA538, {0xE3A0044F, 0xEE000A10}, "帰った後、待たずにまた呼べる。OFFで元に戻す");
    *bsnack += MakePatchEntry("スナック呼び出し時間減らない", 0x004BA52C, {0x1A00002F}, "呼び出している間の残り時間が減らない。OFFで元に戻す");
    *bsnack += MakePatchEntry("呼び出し中スペシャル技無限", 0x004BA608, {0xE3A0044F, 0xEE000A10},
                              "呼び出したスナックのスペシャル技のゲージがいつも満タン。OFFで元に戻す");
    *bsnack += new MenuEntry("味方にしたボスが技で戦う", BossAlly,
                             "ボスのスナックが、敵のボスと同じ技と動きで戦う。\nステージに入る前にONにする");
    *bsnack += new MenuEntry("出現モンスター変更", nullptr, SpawnListMenu,
                             "ダンジョンに湧くモンスターの一覧を作る。次に湧く敵から変わる。\n"
                             "同じモンスターを何回も入れると出やすくなる。全部消すと元に戻る。\n"
                             "ボスと討伐の目標の敵は変わらない。電源を切ると元に戻る");
    MenuFolder *shutter = new MenuFolder("シャッターチャンス関連");
    *shutter += new MenuEntry("シャッターチャンス確定", ShutterChanceSure,
                             "敵を倒すとシャッターチャンスが出る。ダンジョンに入る前にONにする。同時に8体まで");
    *shutter += new MenuEntry("ボス妖怪もシャッターチャンス", ShutterChanceBoss,
                             "ボスもシャッターチャンスの対象にする。確定と一緒に使う");
    *shutter += new MenuEntry("シャッターチャンス即成功", ShutterChanceInstant, "シャッターチャンスが始まった瞬間に成功になる。3・2・1も出ない");
    *bsnack += shutter;
    MenuFolder *enemy = new MenuFolder("敵関連");
    *enemy += new MenuEntry("全ての敵が向かって来る", AllEnemiesAggro);
    *enemy += WithOption(new MenuEntry("敵モンスター全員に持たせる", EnemyCarry, EnemyCarryMenu,
                                          "敵が鍵か宝箱を背負って出てきて、倒すと落とす。物は歯車から。\n"
                                          "ONにした後に出てくる敵から変わる"),
                            Cyan("宝箱"));
    *bsnack += enemy;
    *battle += bsnack;

    MenuFolder *mission = new MenuFolder("ミッション");
    *mission += new MenuEntry("ミッション強制クリア", MissionClear, "一度だけ実行");
    *mission += new MenuEntry("ミッション強制失敗", MissionFail, "一度だけ実行");
    *mission += MakeHookEntry("クエストクリア後即脱出", 0x004AB4B4, {0xE3A0C5F7, 0xE58DC008, 0xE12FFF1E});
    *mission += MakePatchEntry("ドレスコード無視", 0x0045D6A8, {0xE3B05000}, "装備の条件を満たしていなくても出発できる。OFFで元に戻る");
    *battle += mission;

    MenuFolder *map = new MenuFolder("地図関連コード");
    *map += new MenuEntry("地図全部表示", RevealMap,
                          "ダンジョンの地図を最初から全部開く。宝箱や敵の印も一緒に見える。\n"
                          "OFFにしても、開いた地図はその階の間は残る");
    *map += new MenuEntry("宝箱全部表示", RevealChests,
                          "まだ開けていない宝箱を全部地図に出す。\n"
                          "OFFにしても、その階の間は残る");
    *map += new MenuEntry("罠全部表示", RevealTraps, "隠れている罠を全部見えるようにする。OFFで元に戻る");
    *battle += map;

    MenuFolder *treasure = new MenuFolder("お宝ハック");
    *treasure += MakePatchEntry("お宝チラ見せ", 0x005EAB80, {0xE25A0001});
    AddTreasureSlotEntries(treasure);
    *battle += treasure;

    MenuFolder *drop = new MenuFolder("ドロップハック");
    *drop += WithOption(new MenuEntry("回避で宝箱生成", DodgeChest, DodgeChestMenu,
                                          "ダンジョンで回避すると、その場所に宝箱が出る。種類は歯車から"),
                            Cyan("宝箱"));
    *drop += new MenuEntry("回避でアイテムドロップ", DodgeItem);
    *battle += drop;

    MenuFolder *other = new MenuFolder("その他のバトルコード");
    *other += new MenuEntry("グレイトポイントMAX", MaxGreatPoint, "深淵ダンジョンのみ有効");
    *other += new MenuEntry("街ダンジョン化", TownDungeon,
                            "街でONにすると、その場でダンジョンになってモンスターが出る。\n"
                            "OFFにするか、ゲームのメニューからリタイアすると街に戻る。\n"
                            "使う前にセーブしておく。通信中は使えない");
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
    *snack += new MenuEntry("全スナックステータス9999", nullptr, SnackStatusMenu, "0ー9999で入力");
    *snack += sw::CreateBulkSnackEntry("全スナック変更", 0);
    *snack += sw::CreateBulkSnackEntry("全スナックキズナ変更", 1);
    *snack += new MenuEntry("フレン度MAX", MaxFriendship);
    *snack += new MenuEntry("ボススナックの大きさ補正", BossScaleFix,
                            "ゲームの元データで小さく出るボスのスナックを元の大きさにする。\n"
                            "聖王デミグラス 0.5 → 1.0、ヴァンパイア・地獄のジョーカー 0.85 → 1.0。OFF で元に戻す");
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
    *misc += MakePatchEntry("朝6時まで待たずにイベント復活", 0x00642BEC, {0xE3A00001}, "建物などに出入りすると1日1回イベントが復活する");
    *misc += MakeFairyponEntry();
    menu += misc;

    // ===== 設定（いちばん下） =====
    // ---- 解析（アドレス監視・BP・WP・電卓）。設定のすぐ上 ----
    MenuFolder *debug = new MenuFolder("解析");
    *debug += new MenuEntry("アドレス監視", nullptr, dbg::AddressMonitorMenu,
                            "上画面の左下に、登録したアドレスと値（4 バイト、16 進）を出し続ける。\n登録・変更・削除は歯車から");
    *debug += new MenuEntry("ブレークポイント管理", nullptr, dbg::BreakpointMenu,
                            "置いた場所を通ったら、ゲームを止めてレジスタとスタックを出す（4 バイト境界の ARM 命令だけ）。\n"
                            "止まっている間: A レジスタの変更 / Hex Editor、X 有効・無効 / 削除、B 続行。メニューも開ける");
    *debug += new MenuEntry("ウォッチポイント管理", nullptr, dbg::WatchpointMenu,
                            "指定したアドレスを読む / 書く命令を、止めずに記録する（CPU のウォッチポイント、最大 2）。\n"
                            "新しい命令は上画面に通知。記録は「ヒットしたアドレス」から");
    *debug += new MenuEntry("電卓", nullptr, dbg::CalculatorMenu,
                            "プログラマー電卓。HEX / DEC / OCT / BIN、QWORD〜BYTE、ビット演算とシフト");
    menu += debug;

    MenuFolder *settings = new MenuFolder("設定");
    MenuEntry *bossKeep = new MenuEntry("ボス技・ボススナック保存", nullptr, BossKeep,
        "ON の間、ロード時にボス技（技表に無いワザ / ブレイク）が振り直されない。\n"
        "ボスにしたスナックが一覧から外れない。\n起動時に ON。A（⚙️）で ON / OFF を切り替える");
    *settings += bossKeep;
    *settings += new MenuEntry("3gxを更新", nullptr, Updater::Run,
                               std::string("GitHub から最新版（と変換辞書）を取得して差し替える\n今のバージョン: ") + PLUGIN_VERSION);
    static MenuEntry *flickTap = new MenuEntry("フリック入力: タップでも切り替え", [](MenuEntry *) {},
        "文字入力のかなのキーを、続けてタップしたときの動き。\n"
        "OFF: 「あ」を2回タップすると「ああ」（フリックのみ）\n"
        "ON: 「あ」を2回タップすると「い」（1秒ほど待つと同じ文字を続けられる）");
    *settings += flickTap;
    JpFlickTapCycle = [] { return flickTap->IsActivated(); };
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
    menu->OnNewFrame = [](Time) { ThemeTick(); };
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
