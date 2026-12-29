// C++20 / StoryMenu.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update build — ストーリースキップの画面
// 話の本体は Mission.cpp。ここは一緒に実行する物を選ぶ画面と、実行の順番だけ
#include "Cheats.hpp"
#include "EditorCommon.hpp"
#include "Editor.hpp"
#include "Game.hpp"
#include "Player.hpp"
#include <algorithm>
#include <string>
#include <vector>

namespace SW {
using namespace CTRPluginFramework;
using sw::Canvas;
using sw::Rect;
namespace pal = sw::pal;

namespace {

enum { Lv, TRank, Human, Passed, Cleared, Liked, Titles, Snape, Item, Snack, Jara, Wear, Looks, kRows, Close = kRows, Run, kCount };

struct Row {
    const char *name;
    int min, max, value;      // max 0 = 数が無い
    bool on;
    const char *note;
};

// 初めから全部 ON で最大。変えた値はゲームを終えるまで残る
Row sRows[kRows] = {
    {"プレイヤーLv", 1, 200, 200, true, "プレイヤーのレベル"},
    {"Tランク", 0, 999, 999, true, "Tランク"},
    {"人間性Lv", 0, 5, 5, true, "7項目とも、このレベルにする"},
    {"すれ違った回数", 0, 9999, 9999, true, "なかよしブックの、すれ違った回数"},
    {"クエスト数", 0, 9999, 9999, true, "なかよしブックの、クエストクリア数"},
    {"いいよね回数", 0, 9999, 9999, true, "「いいよね」された回数"},
    {"称号 全部解放", 0, 0, 0, true, "称号を全部解放する"},
    {"スナペディア100%", 0, 0, 0, true, "図鑑を全部登録する。物は増えない"},
    {"アイテム", 1, 999, 999, true, "全部この数に。だいじなもの入手、ギラン・CP最大"},
    {"スナック", 0, 14, 14, true, "持っていないスナックを1体ずつ。数はきずな。ボス抜き"},
    {"ジャラ", 1, 10, 10, true, "持っていないジャラを1個ずつ。数はジャラレベル"},
    {"ファッション", 1, 5, 5, true, "持っていない防具を1個ずつ。数はぼうぐレベル"},
    {"見た目チェンジ", 0, 0, 0, true, "髪型・目・輪郭・声を全部選べるようにする"},
};

constexpr int kRowH = 19, kTop = 32;
Rect RectOf(int i) {
    if (i < Item) return {11, kTop + i * kRowH, 157, kRowH - 1};
    if (i < kRows) return {172, kTop + 21 + (i - Item) * 23, 137, 22};
    if (i == Close) return {12, 208, 92, 22};
    return {112, 208, 196, 22};
}
Rect ValueOf(int i) {
    const Rect r = RectOf(i);
    const int w = i < Item ? 42 : 38;
    return {r.R() - w - 1, r.y + 1, w, r.h - 2};
}

std::string ValueText(int i) {
    const Row &r = sRows[i];
    if (i == Snack) return "♡" + std::to_string(r.value / 2) + (r.value & 1 ? ".5" : "");
    return (i == Jara || i == Wear ? "Lv" : "") + std::to_string(r.value);
}

void EditValue(int i) {
    Row &r = sRows[i];
    if (r.max == 0) return;
    if (i == Snack) {
        float v = r.value / 2.0f;
        if (Keyboard("きずな（0〜7、0.5刻み）").Open(v, v) < 0) return;
        r.value = !(v > 0.0f) ? 0 : v >= 7.0f ? 14 : static_cast<int>(v * 2.0f + 0.5f);
    } else {
        Keyboard kb(std::string(r.name) + "（" + std::to_string(r.min) + "〜" + std::to_string(r.max) + "）");
        kb.IsHexadecimal(false);
        u32 v = r.value;
        if (kb.Open(v, v) < 0) return;
        r.value = static_cast<int>(std::min<u32>(std::max<u32>(v, r.min), r.max));
    }
    r.on = true;
}

void Draw(Canvas &bot, Canvas &top, int focus) {
    top.Clear(pal::Black);
    top.Text(12, 10, "ストーリースキップ", pal::Title);
    top.Text(12, 36, "本編・第11章・DLCの話と、町の人の依頼が", pal::Text);
    top.Text(12, 54, "全部終わった状態になります。", pal::Text);
    top.Text(12, 72, "下画面でONの物も一緒に実行します。", pal::Text);
    if (focus < kRows) {
        top.Text(12, 108, sRows[focus].name, pal::Label);
        top.Text(12, 126, sRows[focus].note, pal::Text);
        top.Text(12, 144, sRows[focus].max ? "A：ON / OFF　　Y：数を変える" : "A：ON / OFF", pal::TextDim);
    }
    top.Text(12, 184, "町で使ってください。元に戻せません。", pal::Unsaved);
    top.Text(12, 202, "最後のセーブ画面で「はい」を選ぶまでは、", pal::TextDim);
    top.Text(12, 220, "セーブデータは変わりません。", pal::TextDim);
    top.Present(OSD::GetTopScreen());

    DrawWindow(bot);
    DrawTitle(bot, "ストーリースキップ", 170);
    bot.Text(174, kTop + 2, "全部入手する物", pal::Label);
    for (int i = 0; i < kRows; ++i) {
        const Row &r = sRows[i];
        const Rect a = RectOf(i), box{a.x + 3, a.y + (a.h - 12) / 2, 12, 12};
        const int ty = a.y + (a.h - 16) / 2;
        bot.Box(box, r.on ? pal::Green : pal::FrameGrey);
        if (r.on) bot.Fill(box.Inset(3), pal::Green);
        bot.Text(a.x + 20, ty, r.name, r.on ? pal::Text : pal::TextDim);
        if (r.max) {
            const Rect v = ValueOf(i);
            bot.Fill(v, pal::PillFill);
            bot.Box(v, pal::PillEdge);
            bot.TextC(v, ValueText(i), r.on ? pal::Unsaved : pal::TextDim);
        }
    }
    bot.Text(14, 189, "A：ON / OFF　Y：数を変える", pal::TextDim);
    DrawButton(bot, RectOf(Close), "とじる");
    DrawButton(bot, RectOf(Run), "実行する");
    DrawFocus(bot, RectOf(focus));
    bot.Present(OSD::GetBottomScreen());
}

// 「実行する」で true
bool Choose() {
    std::vector<Rect> rects;
    for (int i = 0; i < kCount; ++i) rects.push_back(RectOf(i));
    Canvas bot(320, 240), top(400, 240);
    sw::Redraw rd;
    int focus = Run;
    for (;;) {
        const sw::Input in = sw::Input::Poll();
        int act = -1, edit = -1;
        const int dx = in.pressed & Key::DPadRight ? 1 : in.pressed & Key::DPadLeft ? -1 : 0;
        const int dy = in.pressed & Key::DPadDown ? 1 : in.pressed & Key::DPadUp ? -1 : 0;
        if (dx || dy) { focus = sw::MoveFocus(rects, focus, dx, dx ? 0 : dy); rd.Mark(); }
        if (in.pressed & Key::A) act = focus;
        if ((in.pressed & Key::Y) && focus < kRows) edit = focus;
        if (in.pressed & Key::B) return false;
        if (in.tap)
            for (int i = 0; i < kCount; ++i)
                if (rects[i].Hit(in.tx, in.ty)) {
                    focus = i;
                    if (i < kRows && sRows[i].max && ValueOf(i).Hit(in.tx, in.ty)) edit = i;
                    else act = i;
                    rd.Mark();
                }
        if (act == Close) return false;
        if (act == Run) return true;
        if (act >= 0) { sRows[act].on = !sRows[act].on; rd.Mark(); }
        if (edit >= 0) { EditValue(edit); rd.Mark(); }
        if (rd.Need()) { Draw(bot, top, focus); rd.Done(); }
        sw::EndFrame();
    }
}

const char *NotReady() {
    if (!PlayerReady() || !BagReady()) return "セーブを読み込んで、町を歩ける時に\nもう一度実行してください";
    if (GetBattleManager()) return "ダンジョンの外で使ってください";
    return StoryNotReady();
}

std::string Execute() {
    std::string got, bad;
    const auto add = [](std::string &s, const std::string &t) { s += (s.empty() ? "" : "・") + t; };
    StoryRaiseLimits();
    static const GiveKind kinds[] = {GiveKind::Item, GiveKind::Snack, GiveKind::Jara, GiveKind::Fashion};
    for (int i = Item; i <= Wear; ++i) {
        if (!sRows[i].on) continue;
        const GiveResult r = GiveAll(kinds[i - Item], sRows[i].value);
        if (!r.ok) { add(bad, sRows[i].name); continue; }
        add(got, sRows[i].name + std::to_string(r.made));
        if (r.made < r.total) add(bad, sRows[i].name + std::to_string(r.total - r.made));
    }
    const u32 left = StoryGiveAll();
    if (left) add(bad, "話の物" + std::to_string(left));
    const auto num = [](int i) { return sRows[i].on ? sRows[i].value : -1; };
    PlayerExtras x;
    x.level = num(Lv);
    x.tRank = num(TRank);
    x.humanity = num(Human);
    x.passed = num(Passed);
    x.cleared = num(Cleared);
    x.liked = num(Liked);
    x.titles = sRows[Titles].on;
    x.snapedia = sRows[Snape].on;
    x.looks = sRows[Looks].on;
    const std::string no = SetPlayerExtras(x);
    if (!no.empty()) add(bad, no);
    StoryStart();
    std::string t = "メニューを閉じるとセーブ画面が開きます。\n「はい」を選ぶとセーブされます。";
    if (!got.empty()) t += "\n\n新しく入手:\n" + got;
    if (!bad.empty()) t += "\n\nできなかった物:\n" + bad;
    return t;
}

} // namespace

void StorySkipMenu(MenuEntry *) {
    if (!IsSupportedBuild()) return;
    if (const char *why = NotReady()) {
        MessageBox box(why);
        box();
        return;
    }
    if (!sw::EnsureEditorMemory(400u * 1024)) return;
    Process::Pause();
    const bool run = Choose();
    Process::Play();
    sw::ReleaseEditorMemory();
    sw::RestoreEditorMenuScreens();
    if (!run) return;
    MessageBox box(Execute());
    box();
}

} // namespace SW
