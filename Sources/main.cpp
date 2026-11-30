#include <3ds.h>

#include <CTRPluginFramework.hpp>

#include "Cheats.hpp"
#include "Game.hpp"
#include "Updater.hpp"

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

static void InitMenu(PluginMenu &menu) {
    // ----- 移動・映像 -----
    MenuFolder *move = new MenuFolder("移動・映像");
    *move += WithHotkeys(WithOption(new MenuEntry("座標移動", CoordinateMove, CoordinateMoveMenu,
                                                  "修飾キー＋十字キーで水平移動、上昇キー／下降キーで上下移動。\n"
                                                  "キーはHotkeysから変更、移動量は歯車から変更。"),
                                    "12.0"),
                         {Hotkey(Key::B, "水平移動の修飾キー（＋十字キー）"), Hotkey(Key::ZR, "上昇"),
                          Hotkey(Key::ZL, "下降")});
    *move += WithHotkeys(new MenuEntry("ムーンジャンプ", MoonJump, "押している間上昇（30/60FPS対応）"),
                         {Hotkey(Key::B, "上昇")});
    *move += MakeHookEntry("移動スピード3倍", 0x002B4838, {0xE3A00002, 0xE12FFF1E}, "移動速度のレベルを返す処理で 0 → 2 にする");
    *move += new MenuEntry("低速落下", SlowFall);
    *move += new MenuEntry("壁貫通", WallThrough);
    *move += WithOption(new MenuEntry("移動速度変更", MoveSpeed, MoveSpeedMenu, "移動速度の定数(0x636354)を変更。倍率は歯車から"), "×2.0");
    *move += WithOption(new MenuEntry("ゲームスピード変更", GameSpeed, GameSpeedMenu, "OFFで×1.0に戻す"), "×2.0");
    *move += WithOption(new MenuEntry("FPS変更", FpsChange, FpsChangeMenu, "OFFで30FPSに戻す"), "60FPS");
    *move += new MenuEntry("視点切り替え", CameraSwitch);
    *move += WithHotkeys(new MenuEntry("回転", Rotate, "押している間、向きが回る"), {Hotkey(Key::A, "回転")});
    *move += new MenuEntry("空中歩行", AirWalk, "未検証");
    *move += new MenuEntry("上画面真っ黒", BlackTopScreen);
    *move += new MenuEntry("下画面真っ黒", BlackBottomScreen);
    *move += new MenuEntry("世界がバグる", WorldGlitch, "OFFで元に戻す");
    menu += move;

    // ----- バトル・ミッション -----
    MenuFolder *battle = new MenuFolder("バトル・ミッション");

    MenuFolder *hp = new MenuFolder("HP・ダメージ");
    *hp += new MenuEntry("無敵（受けるダメージ0）", Invincible, "自分だけ");
    *hp += new MenuEntry("死なない（HP1で耐える）", NoDeath, "自分だけ");
    *hp += new MenuEntry("一撃（ボス瞬殺）", OneHit, "自分の攻撃だけ999999ダメージ");
    *hp += new MenuEntry("HP吸収（与ダメの1/4回復）", HpDrain, "自分の攻撃だけ");
    *hp += new MenuEntry("HP無限", InfiniteHp, "最大HPを現在HPに毎フレーム書き戻す");
    *hp += new MenuEntry("HP0（自爆）", SelfDestruct, "一度だけ実行");
    *hp += MakePatchEntry("ライフポイント最大値", 0x00419B48, {0xE3A01FFA});
    *battle += hp;

    MenuFolder *skill = new MenuFolder("技");
    *skill += WithOption(new MenuEntry("即技発動", InstantSkill, InstantSkillMenu,
                                       "自分の技だけ。攻撃判定を即出し、技のモーションを最初から最後まで速く再生する。\n"
                                       "斬撃飛ばし・ビームは通常の速さ・長さ。\n倍率は歯車から変更（標準15）"),
                         "×15");
    *skill += new MenuEntry("無反動", NoRecoil,
                            "自分の攻撃時のモーション（反動）を消す。\n"
                            "注意: 攻撃のエフェクトはモーションから出ているので、エフェクトも出なくなる");
    *skill += new MenuEntry("技クールタイム無し（技連射）", NoCooldown, "技ゲージも減らない");
    *skill += MakeHookEntry("Xボタン技無限", 0x0041624C, {0xE3A01000, 0xE3A02000, 0xE12FFF1E});
    *skill += new MenuEntry("チャージ不要（溜め技が即最大）", NoCharge);
    *skill += new MenuEntry("JP常にMAX", MaxJp);
    *battle += skill;

    MenuFolder *gauge = new MenuFolder("ゲージ");
    *gauge += new MenuEntry("ジャラブレイクゲージMAX", MaxJaraBreak);
    *gauge += new MenuEntry("スナック呼び出しでゲージが減らない", NoSnackGaugeCost);
    *gauge += new MenuEntry("スナックバーファスターUP", FastSnackBar);
    *battle += gauge;

    MenuFolder *stat = new MenuFolder("ステータス強化");
    *stat += new MenuEntry("回復速度上昇", FastRecovery);
    *stat += new MenuEntry("攻撃速度上昇", FastAttack);
    *stat += new MenuEntry("クリティカル率が非常に高くなる", HighCritRate);
    *stat += new MenuEntry("クリティカルパワーアップ", HighCritPower);
    *stat += new MenuEntry("シュートチャンスが非常に高くなる", HighShootChance);
    *stat += new MenuEntry("敵が高確率でアイテムを落とす", HighDropRate);
    *stat += new MenuEntry("EXP高速UP", FastExp);
    *battle += stat;

    MenuFolder *attack = new MenuFolder("攻撃・回避");
    *attack += new MenuEntry("AXYボタン長押しで自動連打", AutoRapid, "ボタンを押しっぱなしで技を連打する");
    *attack += MakeHookEntry("三段攻撃ループ可能", 0x004E6874,
                             {0xE1A0000A, 0xE92D4002, 0xE5501180, 0xE2511003, 0x05401180, 0xE8BD8002});
    *attack += MakeHookEntry("ダメージブースト", 0x0048F744,
                             {0xE92D4002, 0xE5961004, 0xE3510002, 0xC3E00208, 0xE5840008, 0xE8BD8002});
    *attack += new MenuEntry("必ずクリティカル", AlwaysCritical, "自分の攻撃だけ");
    *attack += new MenuEntry("常に回避", AlwaysEvade);
    *attack += MakeHookEntry("全回避（ROM版）", 0x0048DC88,
                             {0xE3A00000, 0xE92D4002, 0xE5961004, 0xE3510003, 0xB3A00001, 0xE8BD8002});
    *attack += new MenuEntry("全ての敵が向かって来る", AllEnemiesAggro);
    *battle += attack;

    MenuFolder *mission = new MenuFolder("ミッション");
    *mission += new MenuEntry("ミッション強制クリア", MissionClear, "一度だけ実行");
    *mission += new MenuEntry("ミッション強制失敗", MissionFail, "一度だけ実行");
    *mission += MakeHookEntry("クエストクリア後即脱出", 0x004AB4B4, {0xE3A0C000, 0xE58DC008, 0xE12FFF1E});
    *mission += new MenuEntry("全ミッションクリア", AllMissionsClear, "一度だけ実行。セーブデータに残るので注意");
    *mission += new MenuEntry("ストーリースキップ", StorySkip, "一度だけ実行。セーブデータに残るので注意");
    *battle += mission;

    MenuFolder *treasure = new MenuFolder("お宝ハック");
    *treasure += MakePatchEntry("お宝チラ見せ", 0x005EAB80, {0xE25A0001});
    *battle += treasure;

    MenuFolder *other = new MenuFolder("その他のバトルコード");
    *other += new MenuEntry("ボス座標移動", BossMove, "Cスティックでボスを動かす");
    *other += new MenuEntry("攻撃効かない", NoDamageTaken, "未検証");
    *other += MakePatchEntry("敵味方攻撃不可能", 0x004B7FA4, {0xECC19A06});
    *other += new MenuEntry("グレイトポイントMAX", MaxGreatPoint, "深淵ダンジョンのみ有効");
    *other += MakePatchEntry("モーション変更", 0x004390D4, {0x50000000});
    *battle += other;

    *battle += MakePatchEntry("戦闘系アイテムを使っても減らない", 0x004A44EC, {0xE1A00000},
                              "コロン・ドリンクを使っても数がそのまま（0x4A44EC の -1 を消す）");
    *battle += new MenuEntry("コロン減らない", InfiniteColon, "常に最大数に書き戻す");
    *battle += new MenuEntry("ドリンク減らない", InfiniteDrink, "常に最大数に書き戻す");
    menu += battle;

    // ----- ジャラ（所持しているジャラを変更する。これから作る） -----
    MenuFolder *jara = new MenuFolder("ジャラ");
    menu += jara;

    // ----- スナック（所持しているスナックを変更する） -----
    MenuFolder *snack = new MenuFolder("スナック");
    *snack += new MenuEntry("全スナックステータス9999", SnackStatusMax);
    *snack += new MenuEntry("フレン度MAX", MaxFriendship);
    menu += snack;

    // ----- アイテム -----
    MenuFolder *item = new MenuFolder("アイテム");
    *item += WithOption(new MenuEntry("ギラン変更", SetMoney, SetMoneyMenu, "金額は歯車から（「表示しない」も選べる）"), "99999999");
    *item += MakePatchEntry("所持金最大", 0x0044A838, {0xE5842004}, "お金が増えたときに最大になる");
    *item += MakeHookEntry("使用後99999999", 0x0044A80C, {0xE59F1000, 0xE12FFF1E, 0x05F5E0FF}, "お金が増減したあと99999999になる");
    *item += WithOption(new MenuEntry("全アイテム数変更", ItemCount, ItemCountMenu, "個数は歯車から"), "999個");
    *item += WithOption(new MenuEntry("全素材数変更", MaterialCount, MaterialCountMenu, "個数は歯車から"), "999個");
    MenuEntry *noConsume = new MenuEntry("アイテムが減らない", NoItemConsume, "「アイテム使用後999」とは同時に使えない");
    MenuEntry *use999 = MakeHookEntry("アイテム使用後999", 0x005151E4, {0xE59F1000, 0xE12FFF1E, 0x000003E7},
                                      "使ったあと999個になる。「アイテムが減らない」とは同時に使えない");
    RegisterItemEntries(noConsume, use999);
    *item += noConsume;
    *item += use999;
    *item += MakePatchEntry("CP最大", 0x003F5964, {0xE5801084});
    *item += new MenuEntry("カルボナーラポイントMAX", MaxCarbonara, "アドレスはギランの位置からの推定（未検証）");
    menu += item;

    // ----- その他 -----
    MenuFolder *misc = new MenuFolder("その他");
    *misc += MakeHookEntry("会話メッセージ高速化", 0x0024FF94, {0xE3A02001, 0xE5C52087, 0xE12FFF1E});
    *misc += MakePatchEntry("クラフトスピード高速化", 0x0051B50C, {0xE3A000FF});
    *misc += MakePatchEntry("全ての衣装を作れる", 0x005876E4, {0xE1A00000});
    *misc += MakeHookEntry("もちものでみためチェンジ", 0x003FC804, {0xE3A00C08, 0xE280000D, 0xE58D0000, 0xE12FFF1E});
    *misc += MakePatchEntry("朝6時まで待たずにイベント復活", 0x00642BEC, {0xE3A00001}, "建物などに出入りすると1日1回イベントが復活する");
    *misc += WithOption(new MenuEntry("フェアリポンから○○", FairyponJump, FairyponJumpMenu,
                                      "フェアリポンを開いたときの遷移先を変える。遷移先は歯車から"),
                        "お宝報酬画面");
    *misc += new MenuEntry("3gxを更新", nullptr, Updater::Run,
                           std::string("GitHub Releases から最新版を取得して差し替える\n今のバージョン: ") + PLUGIN_VERSION);
    menu += misc;
}

int main(void) {
    PluginMenu *menu = new PluginMenu("Snack World", 1, 0, 0,
                                      std::string("スナックワールド (JP) 更新データ v5 用\nバージョン: ") + PLUGIN_VERSION +
                                          "\nhttps://github.com/mnaoki20081106-afk/Snackworld.3gx");
    menu->SynchronizeWithFrame(true);
    menu->ShowWelcomeMessage(false);

    if (!IsSupportedBuild())
        OSD::Notify("Unsupported game version (update data v5 required)", Color::Red); // OSD は日本語が化けるので英字

    InitMenu(*menu);
    Process::SetProcessEventCallback(OnProcessEvent);

    menu->Run();
    delete menu;
    return 0;
}
} // namespace CTRPluginFramework
