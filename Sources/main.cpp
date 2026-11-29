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
    *move += new MenuEntry("低速落下", SlowFall);
    *move += new MenuEntry("壁貫通", WallThrough);
    *move += WithOption(new MenuEntry("移動速度変更", MoveSpeed, MoveSpeedMenu, "移動速度の定数(0x636354)を変更。倍率は歯車から"), "×2.0");
    *move += WithOption(new MenuEntry("ゲームスピード変更", GameSpeed, GameSpeedMenu, "OFFで×1.0に戻す"), "×2.0");
    *move += WithOption(new MenuEntry("FPS変更", FpsChange, FpsChangeMenu, "OFFで30FPSに戻す"), "60FPS");
    *move += new MenuEntry("視点切り替え", CameraSwitch);
    menu += move;

    // ----- バトル -----
    MenuFolder *battle = new MenuFolder("バトル");

    MenuFolder *hp = new MenuFolder("HP・ダメージ");
    *hp += new MenuEntry("無敵（受けるダメージ0）", Invincible, "自分だけ");
    *hp += new MenuEntry("死なない（HP1で耐える）", NoDeath, "自分だけ");
    *hp += new MenuEntry("一撃（ボス瞬殺）", OneHit, "自分の攻撃だけ999999ダメージ");
    *hp += new MenuEntry("HP吸収（与ダメの1/4回復）", HpDrain, "自分の攻撃だけ");
    *hp += new MenuEntry("HP無限", InfiniteHp, "最大HPを現在HPに毎フレーム書き戻す");
    *hp += new MenuEntry("HP0（自爆）", SelfDestruct, "一度だけ実行");
    *battle += hp;

    MenuFolder *skill = new MenuFolder("技");
    *skill += WithOption(new MenuEntry("即技発動", InstantSkill, InstantSkillMenu,
                                       "自分の技だけ。攻撃判定を即出し、技モーションを一瞬で再生する。\n"
                                       "モーションの再生速度は歯車から変更（標準100）"),
                         "×100");
    *skill += new MenuEntry("無反動", NoRecoil, "自分の被弾リアクション（のけぞり）を止める。\n自分の技を使ってから約2秒間は止めないので、攻撃のエフェクトは出る");
    *skill += new MenuEntry("（調査）無反動の動作ログ", NoRecoilProbe,
                            "無反動と一緒にONにすると、自分の動作が始まるたびに\n「枠・種類・動作データ」を通知する。\n被弾したときと技を使ったときの通知を教えてください");
    *skill += new MenuEntry("技クールタイム無し（技連射）", NoCooldown, "技ゲージも減らない");
    *skill += new MenuEntry("JP常にMAX", MaxJp);
    *skill += new MenuEntry("チャージ不要（溜め技が即最大）", NoCharge);
    *battle += skill;

    MenuFolder *gauge = new MenuFolder("ゲージ・スナック");
    *gauge += new MenuEntry("ジャラブレイクゲージMAX", MaxJaraBreak);
    *gauge += new MenuEntry("スナック呼び出しでゲージが減らない", NoSnackGaugeCost);
    *battle += gauge;

    *battle += new MenuEntry("必ずクリティカル", AlwaysCritical, "自分の攻撃だけ");
    *battle += new MenuEntry("常に回避", AlwaysEvade);

    MenuFolder *items = new MenuFolder("コロン・ドリンク");
    *items += new MenuEntry("コロン減らない", InfiniteColon);
    *items += new MenuEntry("ドリンク減らない", InfiniteDrink);
    *battle += items;

    MenuFolder *mission = new MenuFolder("ミッション");
    *mission += new MenuEntry("ミッション強制クリア", MissionClear, "一度だけ実行");
    *mission += new MenuEntry("ミッション強制失敗", MissionFail, "一度だけ実行");
    *battle += mission;
    menu += battle;

    // ----- プレイヤー -----
    MenuFolder *player = new MenuFolder("プレイヤー");
    *player += WithOption(new MenuEntry("ギラン変更", SetMoney, SetMoneyMenu, "金額は歯車から"), "99999999");
    *player += WithOption(new MenuEntry("全アイテム数変更", ItemCount, ItemCountMenu, "個数は歯車から"), "999個");
    *player += WithOption(new MenuEntry("全素材数変更", MaterialCount, MaterialCountMenu, "個数は歯車から"), "999個");
    *player += new MenuEntry("アイテムが減らない", NoItemConsume);
    *player += new MenuEntry("全スナックステータス9999", SnackStatusMax);
    *player += new MenuEntry("全ミッションクリア", AllMissionsClear, "一度だけ実行。セーブデータに残るので注意");
    *player += new MenuEntry("ストーリースキップ", StorySkip, "一度だけ実行。セーブデータに残るので注意");
    *player += WithOption(new MenuEntry("フェアリポンから○○", FairyponJump, FairyponJumpMenu,
                                        "フェアリポンを開いたときの遷移先を変える。遷移先は歯車から"),
                          "お宝報酬画面");
    menu += player;

    // ----- その他 -----
    menu += new MenuEntry("3gxを更新", nullptr, Updater::Run,
                          std::string("GitHub Releases から最新版を取得して差し替える\n今のバージョン: ") + PLUGIN_VERSION);
}

int main(void) {
    PluginMenu *menu = new PluginMenu("Snack World", 1, 0, 0,
                                      std::string("スナックワールド (JP) 更新データ v5 用\nバージョン: ") + PLUGIN_VERSION +
                                          "\nhttps://github.com/mnaoki20081106-afk/Snackworld.3gx");
    menu->SynchronizeWithFrame(true);
    menu->ShowWelcomeMessage(false);

    if (!IsSupportedBuild())
        OSD::Notify("対応していないバージョンです（更新データ v5 が必要）", Color::Red);

    InitMenu(*menu);
    Process::SetProcessEventCallback(OnProcessEvent);

    menu->Run();
    delete menu;
    return 0;
}
} // namespace CTRPluginFramework
