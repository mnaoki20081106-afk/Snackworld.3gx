#include <3ds.h>

#include <CTRPluginFramework.hpp>

#include "Cheats.hpp"
#include "Game.hpp"
#include "Updater.hpp"
#include "Editor.hpp"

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
    // ===== 移動・映像 =====
    MenuFolder *move = new MenuFolder("移動・映像");
    *move += WithHotkeys(WithOption(new MenuEntry("座標移動", CoordinateMove, CoordinateMoveMenu,
                                                  "B+十字キーで水平移動、ZRで上昇、ZLで下降。移動量12.0\n"
                                                  "キーはHotkeysから、移動量は歯車から変更"),
                                    "12.0"),
                         {Hotkey(Key::B, "水平移動の修飾キー（＋十字キー）"), Hotkey(Key::ZR, "上昇"),
                          Hotkey(Key::ZL, "下降")});
    *move += WithHotkeys(new MenuEntry("ムーンジャンプ", MoonJump, "Bを押している間上昇（30/60FPS対応）"),
                         {Hotkey(Key::B, "上昇")});
    *move += new MenuEntry("低速落下", SlowFall);
    *move += new MenuEntry("壁貫通", WallThrough, "OFFで元に戻す");
    *move += WithOption(new MenuEntry("移動速度変更", MoveSpeed, MoveSpeedMenu, "移動速度の定数(0x636354)を変更。OFFで元に戻す。倍率は歯車から"), "×2.0");
    *move += MakeGameSpeedEntry("ゲームスピード ×1.0", 1.0f, "×1.0が通常");
    *move += MakeGameSpeedEntry("ゲームスピード ×2.0", 2.0f);
    *move += MakeGameSpeedEntry("ゲームスピード ×3.0", 3.0f);
    *move += MakeGameSpeedEntry("ゲームスピード ×5.0", 5.0f);
    *move += MakeGameSpeedEntry("ゲームスピード ×10.0", 10.0f);
    *move += MakeFpsEntry("15FPS", 0x401);
    *move += MakeFpsEntry("30FPS（通常）", 0x201);
    *move += MakeFpsEntry("60FPS", 0x101);
    *move += new MenuEntry("視点切り替え", CameraSwitch, "OFFで元に戻す");
    *move += WithHotkeys(new MenuEntry("回転", Rotate, "Aを押している間、向きが回る"), {Hotkey(Key::A, "回転")});
    *move += new MenuEntry("空中歩行", AirWalk, "未検証");
    *move += new MenuEntry("上画面真っ黒", BlackTopScreen);
    *move += new MenuEntry("下画面真っ黒", BlackBottomScreen);
    *move += MakePatchEntry("モーション変更", 0x004390D4, {0x50000000}, "OFFで元に戻す");
    *move += new MenuEntry("世界がバグる", WorldGlitch, "OFFで元に戻す");
    menu += move;

    // ===== バトル・ミッション =====
    MenuFolder *battle = new MenuFolder("バトル・ミッション");

    MenuFolder *hp = new MenuFolder("HP・ダメージ");
    *hp += new MenuEntry("無敵（受けるダメージ0）", Invincible, "自分だけ");
    *hp += new MenuEntry("死なない（HP1で耐える）", NoDeath, "自分だけ");
    *hp += new MenuEntry("一撃（ボス瞬殺）", OneHit, "自分の攻撃だけ999999ダメージ");
    *hp += new MenuEntry("HP吸収（与ダメの1/4回復）", HpDrain, "自分の攻撃だけ");
    *hp += new MenuEntry("HP無限", InfiniteHp, "最大HPを現在HPに毎フレーム書き戻す");
    *hp += new MenuEntry("HP0（自爆）", SelfDestruct, "一度だけ実行");
    *hp += new MenuEntry("常に回避", AlwaysEvade);
    *hp += MakeHookEntry("全回避（ROM版）", 0x0048DC88,
                         {0xE3A00000, 0xE92D4002, 0xE5961004, 0xE3510003, 0xB3A00001, 0xE8BD8002});
    *hp += new MenuEntry("攻撃効かない", NoDamageTaken, "未検証");
    *hp += MakePatchEntry("敵味方攻撃不可能", 0x004B7FA4, {0xECC19A06});
    *hp += new MenuEntry("全ての敵が向かって来る", AllEnemiesAggro);
    *hp += MakePatchEntry("ライフポイント最大値", 0x00419B48, {0xE3A01FFA});
    *hp += MakePatchEntry("戦闘系アイテムを使っても減らない", 0x004A44EC, {0xE1A00000},
                          "コロン・ドリンクを使っても数がそのまま（0x4A44EC の -1 を消す）");
    *hp += new MenuEntry("コロン減らない", InfiniteColon, "常に最大数に書き戻す");
    *hp += new MenuEntry("ドリンク減らない", InfiniteDrink, "常に最大数に書き戻す");
    *battle += hp;

    MenuFolder *skill = new MenuFolder("技");
    *skill += WithOption(new MenuEntry("即技発動", InstantSkill, InstantSkillMenu,
                                       "自分の技だけ。攻撃判定を即出し、モーションを最初から最後まで速くする。\n"
                                       "斬撃・ビームは通常の速さと長さ。倍率は歯車から（標準15）"),
                         "×15");
    *skill += new MenuEntry("AXYボタン長押しで自動連打", AutoRapid, "ボタンを押しっぱなしで技を連打する");
    *skill += new MenuEntry("技クールタイム無し（技連射）", NoCooldown, "技ゲージも減らない");
    *skill += new MenuEntry("無反動", NoRecoil,
                            "自分の攻撃時のモーション（反動）を消す。\n"
                            "注意: 攻撃のエフェクトはモーションから出ているので、エフェクトも出なくなる");
    *skill += MakeHookEntry("三段攻撃ループ可能", 0x004E6874,
                            {0xE1A0000A, 0xE92D4002, 0xE5501180, 0xE2511003, 0x05401180, 0xE8BD8002});
    *skill += new MenuEntry("必ずクリティカル", AlwaysCritical, "自分の攻撃だけ");
    *skill += new MenuEntry("チャージ不要（溜め技が即最大）", NoCharge);
    *skill += new MenuEntry("ジャラブレイクゲージMAX", MaxJaraBreak);
    *skill += new MenuEntry("JP常にMAX", MaxJp);
    *battle += skill;

    MenuFolder *attack = new MenuFolder("攻撃・回避");
    *battle += attack;

    MenuFolder *stat = new MenuFolder("ステータス強化");
    *stat += new MenuEntry("回復速度上昇", FastRecovery);
    *stat += new MenuEntry("攻撃速度上昇", FastAttack);
    *stat += new MenuEntry("シュートチャンスが非常に高くなる", HighShootChance);
    *stat += new MenuEntry("敵が高確率でアイテムを落とす", HighDropRate);
    *stat += new MenuEntry("EXP高速UP", FastExp);
    *battle += stat;

    MenuFolder *bsnack = new MenuFolder("スナック");
    *bsnack += new MenuEntry("スナックよびだしMAX", SnackCallMax,
                             "（仮）0x0C202A44 に 360.0 を書く固定アドレスのコード。ポインタ／ROM化はこれから");
    *bsnack += new MenuEntry("スナック呼び出しでゲージが減らない", NoSnackGaugeCost, "OFFで元に戻す");
    *battle += bsnack;

    MenuFolder *boss = new MenuFolder("ボス");
    *boss += new MenuEntry("ボス座標移動", BossMove, "Cスティックでボスを動かす");
    *boss += new MenuEntry("ボスしぬHP0", BossKill, "未検証。自分以外で最大HPが一番大きいキャラのHPを0にする。一度だけ実行");
    *battle += boss;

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
    *other += new MenuEntry("グレイトポイントMAX", MaxGreatPoint, "深淵ダンジョンのみ有効");
    *battle += other;
    menu += battle;

    // ===== ジャラ =====
    MenuFolder *jara = new MenuFolder("ジャラ");
    *jara += sw::CreateJaraEditorEntry();
    *jara += MakePlaceholder("ぜんジャラへんこう");
    *jara += MakePlaceholder("ぜんジャラレベルへんこう");
    *jara += MakePlaceholder("ぜんジャラワザへんこう");
    *jara += MakePlaceholder("ぜんジャラブレイクへんこう");
    *jara += MakePlaceholder("ぜんおまけパワー1へんこう");
    *jara += MakePlaceholder("ぜんおまけパワー2へんこう");
    menu += jara;

    // ===== スナック =====
    MenuFolder *snack = new MenuFolder("スナック");
    *snack += sw::CreateSnackEditorEntry();
    *snack += new MenuEntry("全スナックステータス9999", SnackStatusMax);
    *snack += MakePlaceholder("ぜんスナックへんこう");
    *snack += MakePlaceholder("ぜんスナックきずなへんこう");
    *snack += new MenuEntry("フレン度MAX", MaxFriendship);
    menu += snack;

    // ===== アイテム =====
    MenuFolder *item = new MenuFolder("アイテム");
    *item += MakeMoneyEntry("ギラン 99999999", 99999999);
    *item += MakeMoneyEntry("ギラン 表示しない（FFFFFFFF）", 0xFFFFFFFF);
    *item += MakePatchEntry("所持金最大", 0x0044A838, {0xE5842004}, "お金が増えたときに最大になる");
    *item += MakeHookEntry("使用後99999999", 0x0044A80C, {0xE59F1000, 0xE12FFF1E, 0x05F5E0FF}, "お金が増減したあと99999999になる");
    *item += MakeItemCountEntry("全アイテム数 1個", 1);
    *item += MakeItemCountEntry("全アイテム数 99個", 99);
    *item += MakeItemCountEntry("全アイテム数 255個", 255);
    *item += MakeItemCountEntry("全アイテム数 999個", 999);
    *item += MakeMaterialCountEntry("全素材数 1個", 1);
    *item += MakeMaterialCountEntry("全素材数 99個", 99);
    *item += MakeMaterialCountEntry("全素材数 255個", 255);
    *item += MakeMaterialCountEntry("全素材数 999個", 999);
    MenuEntry *noConsume = new MenuEntry("アイテムが減らない", NoItemConsume, "「アイテム使用後999」とは同時に使えない");
    MenuEntry *use999 = MakeHookEntry("アイテム使用後999", 0x005151E4, {0xE59F1000, 0xE12FFF1E, 0x000003E7},
                                      "使ったあと999個になる。「アイテムが減らない」とは同時に使えない");
    RegisterItemEntries(noConsume, use999);
    *item += noConsume;
    *item += use999;
    *item += MakePatchEntry("CP最大", 0x003F5964, {0xE5801084});
    menu += item;

    // ===== その他 =====
    MenuFolder *misc = new MenuFolder("その他");
    *misc += MakeHookEntry("会話メッセージ高速化", 0x0024FF94, {0xE3A02001, 0xE5C52087, 0xE12FFF1E});
    *misc += MakePatchEntry("クラフトスピード高速化", 0x0051B50C, {0xE3A000FF});
    *misc += MakePatchEntry("全ての衣装を作れる", 0x005876E4, {0xE1A00000});
    *misc += MakeHookEntry("もちものでみためチェンジ", 0x003FC804, {0xE3A00C08, 0xE280000D, 0xE58D0000, 0xE12FFF1E});
    *misc += MakePatchEntry("朝6時まで待たずにイベント復活", 0x00642BEC, {0xE3A00001}, "建物などに出入りすると1日1回イベントが復活する");
    *misc += MakeFairyponEntry("フェアリポンからお宝報酬画面", 0xA9B);
    *misc += MakeFairyponEntry("フェアリポンからジャラタッチ", 0x834);
    *misc += MakeFairyponEntry("フェアリポンからジャラ変更", 0x7FE);
    *misc += MakeFairyponEntry("フェアリポンから自販機（購入不可）", 0x86A);
    *misc += new MenuEntry("3gxを更新", nullptr, Updater::Run,
                           std::string("GitHub Releases から最新版（と変換辞書）を取得して差し替える\n今のバージョン: ") + PLUGIN_VERSION);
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
