// C++20 / ThemeColors.cpp / CTRPF 3gx — CTRPF の色の変更
//
// 画面と操作は Mana.3gx の色選択に合わせる:
//  上画面: 基本の色 / お気に入りの色（7 × 4）。下画面: 色の四角と色相の帯、H S V R G B のつまみ、ボタン
//  十字キー: 上画面の色を選ぶ、X: 決定、Y: お気に入りを削除、A: 使い方、B: 閉じる
// FavoriteColors.dat の中身（個数、色…）も Mana.3gx と同じ
#include "ThemeColors.hpp"
#include "Cheats.hpp"
#include "FolderIcon.hpp"
#include "Ui.hpp"
#include "CTRPluginFrameworkImpl/Graphics/Renderer.hpp"
#include "CTRPluginFrameworkImpl/Graphics/Window.hpp"
#include <algorithm>
#include <cstring>
#include <vector>

namespace CTRPluginFramework {
const Color *GamingColor = nullptr;     // 下画面のボタンと情報バー（ctrpf/source）が見る
}

namespace SW {
using namespace CTRPluginFramework;
namespace {

constexpr const char *kSpeedFile = "GamingSpeed.bin";   // 虹色の速さ（float。GamingUse の順。v1.0.166 までは 2 つ）
constexpr const char *kFile = "CTRPFColors.bin", *kFavoriteFile = "FavoriteColors.dat";
constexpr const char *kShapeFile = "FolderShape.bin";
constexpr u32 kMagic = 0x314C4F43, kColors = 25, kMaxFavorites = 1000;   // "COL1"
constexpr int kColumns = 7, kPage = kColumns * 4;
constexpr u32 kText = 17;     // メインテキスト、ウィンドウタイトル、選択項目、非選択項目の順
constexpr u32 kBorder = 23;
MenuEntry *sGaming = nullptr;
constexpr u32 kUses = 3;
float sSpeed[kUses] = {1.0f, 1.0f, 1.0f};
constexpr float kSlow = 0.1f, kFast = 10.0f;

const Color kBasic[kPage] = {
    0x000000FF, 0xFFFFFFFF, 0xFF0000FF, 0x00FF00FF, 0x0000FFFF, 0xFFFF00FF, 0x00FFFFFF,
    0xFF00FFFF, 0xC0C0C0FF, 0x808080FF, 0x800000FF, 0x808000FF, 0x008000FF, 0x800080FF,
    0x008080FF, 0x000080FF, 0x0F0F0FFF, 0xA52A2AFF, 0xA9A9A9FF, 0x00BFFFFF, 0x696969FF,
    0x1E90FFFF, 0xDCDCDCFF, 0x228B22FF, 0x32CD32FF, 0xFF8000FF, 0x87CEEBFF, 0x40E0D0FF};

Color sFolder;

// 今使っている色。ゲーミングの間は決めた色（sColors）と違う
Color &InUse(u32 i) {
    FwkSettings &s = FwkSettings::Get();
    auto &k = s.Keyboard;
    auto &c = s.CustomKeyboard;
    Color *const list[kColors] = {
        &k.Background, &k.KeyBackground, &k.KeyBackgroundPressed, &k.KeyText, &k.KeyTextPressed, &k.KeyTextDisabled, &k.Cursor, &k.Input,
        &c.BackgroundMain, &c.BackgroundSecondary, &c.BackgroundBorder, &c.KeyBackground, &c.KeyBackgroundPressed, &c.KeyText,
        &c.KeyTextPressed, &c.ScrollBarBackground, &c.ScrollBarThumb,
        &s.MainTextColor, &s.WindowTitleColor, &s.MenuSelectedItemColor, &s.MenuUnselectedItemColor, &s.BackgroundMainColor,
        &s.BackgroundSecondaryColor, &s.BackgroundBorderColor,
        &sFolder};
    return *list[i];
}

Color sColors[kColors];     // 決めた色

void UseColors() {
    for (u32 i = 0; i < kColors; i++)
        InUse(i) = sColors[i];
    SetFolderColor(sFolder);
}

bool WriteWords(const char *path, const u32 *data, u32 count) {
    File f;
    if (File::Open(f, path, File::RWC | File::TRUNCATE) != 0)
        return false;
    const bool ok = f.Write(data, count * 4) == 0;
    f.Flush();
    f.Close();
    return ok;
}

void SaveColors() {
    u32 data[1 + kColors] = {kMagic};
    for (u32 i = 0; i < kColors; i++)
        data[1 + i] = sColors[i].ToU32();
    if (!WriteWords(kFile, data, 1 + kColors))
        MessageBox("エラー", "色の保存に失敗しました。")();
}

struct Hsv { int h, s, v; };

Hsv ToHsv(const Color &c) {
    const int hi = std::max({c.r, c.g, c.b}), d = hi - std::min({c.r, c.g, c.b});
    if (d == 0)
        return {0, 0, hi};
    int h = hi == c.r ? (c.g - c.b) * 255 / (6 * d) : hi == c.g ? 85 + (c.b - c.r) * 255 / (6 * d) : 170 + (c.r - c.g) * 255 / (6 * d);
    return {h < 0 ? h + 255 : h, (d * 255 + hi / 2) / hi, hi};
}
Color ToRgb(int h, int s, int v) {
    const int x = h * 6 % (255 * 6), part = x / 255, f = x % 255;
    const auto mul = [](int a, int b) { return (a * b + 127) / 255; };
    const u8 p = mul(v, 255 - s), q = mul(v, 255 - mul(s, f)), t = mul(v, 255 - mul(s, 255 - f)), w = v;
    switch (part) {
    case 0: return Color(w, t, p);
    case 1: return Color(q, w, p);
    case 2: return Color(p, w, t);
    case 3: return Color(p, q, w);
    case 4: return Color(t, p, w);
    default: return Color(w, p, q);
    }
}

void Text(const std::string &s, int x, int y, int maxX) {
    Renderer::DrawSysString(s.c_str(), x, y, maxX, Color::White);
}

const sw::Rect kSquare{26, 60, 120, 120}, kHue{171, 60, 20, 120};
const sw::Rect kAdd{26, 32, 120, 18}, kPrev{26, 32, 55, 18}, kNext{91, 32, 55, 18}, kMode{171, 32, 55, 18}, kOk{226, 190, 60, 20};
constexpr int kBarX = 222, kBarY = 60, kBarW = 64, kBarStep = 20;

class ColorPicker {
public:
    explicit ColorPicker(const Color &now) : color(now.r, now.g, now.b), hsv(ToHsv(color)) {
        File f;
        if (File::Open(f, kFavoriteFile, File::READ) != 0)
            return;
        u32 count = 0;
        if (f.GetSize() >= 4 && f.Read(&count, 4) == 0) {
            count = std::min<u32>({count, static_cast<u32>(f.GetSize() / 4 - 1), kMaxFavorites});
            std::vector<u32> raw(count);
            if (count != 0 && f.Read(raw.data(), count * 4) == 0)
                favorites.assign(raw.begin(), raw.end());
        }
        f.Close();
    }

    bool Run(Color &out) {
        for (;;) {
            const sw::Input in = sw::Input::Poll();
            const auto hit = [&](u32 k) { return (in.pressed & k) != 0; };
            if (hit(Key::B))
                return false;
            const int count = Count(), at = page * kPage + cy * kColumns + cx;
            if (hit(Key::DPadRight) && cx < kColumns - 1 && at + 1 < count) cx++;
            if (hit(Key::DPadLeft) && cx > 0) cx--;
            if (hit(Key::DPadDown) && cy < 3 && at + kColumns < count) cy++;
            if (hit(Key::DPadUp) && cy > 0) cy--;
            if (hit(Key::X) && at < count) {
                out = showFavorites ? favorites[at] : kBasic[at];
                return true;
            }
            if (hit(Key::Y) && showFavorites && at < count &&
                MessageBox("注意", "この色を削除しますか？", DialogType::DialogYesNo)())
                Remove(at);
            if (hit(Key::A))
                MessageBox("使い方", "十字キー: 上画面の色を選ぶ\nX: 上画面の色に決定\nY: お気に入りの色を削除\nB: 変えずに閉じる\n\n"
                                     "[お気に入り登録]: 下画面の色を保存\n[モード]: 基本の色 / お気に入り\n[OK]: 下画面の色に決定")();
            if (in.tap) {
                const auto tap = [&](const sw::Rect &r) { return r.Hit(in.tx, in.ty); };
                if (tap(kOk)) {
                    out = color;
                    return true;
                }
                if (tap(kMode) && (showFavorites || !favorites.empty())) {
                    showFavorites = !showFavorites;
                    cx = cy = page = 0;
                } else if (!showFavorites && tap(kAdd)) {
                    Add();
                } else if (showFavorites && tap(kPrev) && page > 0) {
                    page--, cx = cy = 0;
                } else if (showFavorites && tap(kNext) && (page + 1) * kPage < Count()) {
                    page++, cx = cy = 0;
                }
            }
            Drag(in);
            DrawTop();
            DrawBottom();
            Renderer::EndFrame();
        }
    }

private:
    Color color;
    Hsv hsv;
    std::vector<Color> favorites;
    bool showFavorites = false;
    int cx = 0, cy = 0, page = 0, grab = -1;    // grab: 0 = 四角、1 = 色相の帯、2〜7 = つまみ

    int Count() const { return showFavorites ? static_cast<int>(favorites.size()) : kPage; }

    bool SaveFavorites() const {
        std::vector<u32> raw{static_cast<u32>(favorites.size())};
        for (const Color &c : favorites)
            raw.push_back(c.ToU32());
        const bool ok = WriteWords(kFavoriteFile, raw.data(), raw.size());
        if (!ok)
            MessageBox("エラー", "お気に入りカラーの保存に失敗しました。")();
        return ok;
    }
    void Add() {
        const auto it = std::find(favorites.begin(), favorites.end(), color);
        if (it != favorites.end()) {
            MessageBox("失敗", Utils::Format("このカラーは既にNo.%d に登録されています。", static_cast<int>(it - favorites.begin()) + 1))();
        } else if (favorites.size() >= kMaxFavorites) {
            MessageBox("失敗", "お気に入りは 1000 個までです。")();
        } else {
            favorites.push_back(color);
            if (SaveFavorites())
                MessageBox("成功", Utils::Format("No.%d に登録しました。", static_cast<int>(favorites.size())))();
        }
    }
    void Remove(int at) {
        favorites.erase(favorites.begin() + at);
        SaveFavorites();
        const int last = std::max(0, std::min<int>(at, favorites.size() - 1));
        page = last / kPage, cy = last % kPage / kColumns, cx = last % kColumns;
        if (favorites.empty())
            showFavorites = false;
    }

    void Drag(const sw::Input &in) {
        if (!Touch::IsDown()) {
            grab = -1;
            return;
        }
        const UIntVector p = Touch::GetPosition();
        const int x = p.x, y = p.y;
        const auto part = [](int at, int size) { return std::clamp(at, 0, size - 1) * 255 / (size - 1); };
        if (in.tap)
            grab = kSquare.Hit(x, y) ? 0 : kHue.Hit(x, y) ? 1
                 : x >= kBarX - 6 && x < kBarX + kBarW + 6 && y >= kBarY && y < kBarY + 6 * kBarStep ? 2 + (y - kBarY) / kBarStep : -1;
        if (grab < 0)
            return;
        if (grab == 0)
            hsv.s = part(x - kSquare.x, kSquare.w), hsv.v = 255 - part(y - kSquare.y, kSquare.h);
        else if (grab == 1)
            hsv.h = part(y - kHue.y, kHue.h);
        else {
            const int v = part(x - kBarX, kBarW);
            int *const h[3] = {&hsv.h, &hsv.s, &hsv.v};
            u8 *const c[3] = {&color.r, &color.g, &color.b};
            if (grab >= 5) {
                *c[grab - 5] = v;
                const int hue = hsv.h;
                hsv = ToHsv(color);
                if (hsv.s == 0)
                    hsv.h = hue;        // 灰色には色相が無い。帯の位置は残す
                return;
            }
            *h[grab - 2] = v;
        }
        color = ToRgb(hsv.h, hsv.s, hsv.v);
    }

    void DrawTop() const {
        Renderer::SetTarget(TOP);
        Window::TopWindow.Draw(showFavorites ? "お気に入りの色" : "基本の色");
        const Color *list = showFavorites ? favorites.data() : kBasic;
        const int count = Count(), first = page * kPage;
        for (int i = 0; i < kPage && first + i < count; i++) {
            const int x = 65 + i % kColumns * 40, y = 45 + i / kColumns * 40;
            Renderer::DrawRect(x, y, 30, 30, list[first + i], true);
            Renderer::DrawRect(x, y, 30, 30, Color::White, false);
        }
        Renderer::DrawRect(65 + cx * 40 - 3, 45 + cy * 40 - 3, 36, 36, Color::White, false, 2);
        if (showFavorites)
            Text(Utils::Format("Page: %d / %d", page + 1, std::max(1, (count + kPage - 1) / kPage)), 250, 26, 360);
        const int at = first + cy * kColumns + cx;
        if (at < count)
            Text(Utils::Format("#%02X%02X%02X", list[at].r, list[at].g, list[at].b), 65, 200, 160);
        Text("A: 使い方", 270, 200, 360);
    }
    void Button(const sw::Rect &r, const char *label, bool on = true) const {
        Renderer::DrawRect(r.x, r.y, r.w, r.h, on ? Color(52, 56, 70) : Color(28, 28, 32), true);
        Renderer::DrawRect(r.x, r.y, r.w, r.h, on ? Color::White : Color::DimGrey, false);
        int y = r.y + (r.h - 16) / 2;
        Renderer::DrawSysString(label, r.x + (r.w - static_cast<int>(Renderer::GetTextSize(label))) / 2, y, r.R(), on ? Color::White : Color::DimGrey);
    }
    void DrawBottom() const {
        Renderer::SetTarget(BOTTOM);
        Window::BottomWindow.Draw();
        Renderer::DrawRect(22, 22, 276, 196, Color(16, 16, 20), true);      // 背景の色を変えている時も読めるように
        Renderer::DrawRect(kSquare.x - 1, kSquare.y - 1, kSquare.w + 2, kSquare.h + 2, Color::White, false);
        for (int y = 0; y < kSquare.h; y += 2)
            for (int x = 0; x < kSquare.w; x += 2)
                Renderer::DrawRect(kSquare.x + x, kSquare.y + y, 2, 2, ToRgb(hsv.h, x * 255 / 118, 255 - y * 255 / 118), true);
        const int px = kSquare.x + hsv.s * 119 / 255, py = kSquare.y + (255 - hsv.v) * 119 / 255;
        Renderer::DrawRect(px - 3, py - 3, 7, 7, Color::Black, false);
        Renderer::DrawRect(px - 2, py - 2, 5, 5, Color::White, false);
        for (int y = 0; y < kHue.h; y++)
            Renderer::DrawRect(kHue.x, kHue.y + y, 14, 1, ToRgb(y * 255 / 119, 255, 255), true);
        const int hy = kHue.y + hsv.h * 119 / 255;
        Renderer::DrawRect(kHue.x, hy, kHue.w, 1, Color::White, true);
        Renderer::DrawRect(kHue.x + 15, hy - 2, 5, 5, Color::White, true);

        const char *const name[6] = {"H", "S", "V", "R", "G", "B"};
        const int value[6] = {hsv.h, hsv.s, hsv.v, color.r, color.g, color.b};
        for (int i = 0; i < 6; i++) {
            const int y = kBarY + i * kBarStep, x = kBarX + value[i] * (kBarW - 1) / 255;
            Text(name[i], 204, y, 220);
            Renderer::DrawRect(kBarX, y + 6, kBarW, 4, Color::Gray, true);
            Renderer::DrawRect(x - 3, y + 1, 7, 14, Color::White, true);
        }
        Renderer::DrawRect(26, 190, 20, 20, color, true);
        Renderer::DrawRect(26, 190, 20, 20, Color::White, false);
        Text(Utils::Format("#%02X%02X%02X", color.r, color.g, color.b), 52, 192, 140);
        if (showFavorites) {
            Button(kPrev, "戻る", page > 0);
            Button(kNext, "進む", (page + 1) * kPage < Count());
        } else {
            Button(kAdd, "お気に入り登録");
        }
        Button(kMode, "モード", showFavorites || !favorites.empty());
        Button(kOk, "OK");
    }
};

template <u32 I>
void Change(MenuEntry *) {
    Color picked;
    if (ColorPicker(sColors[I]).Run(picked)) {
        sColors[I] = picked;
        UseColors();
        SaveColors();
    }
}
// フォルダの形の一覧。十字キーか下画面で選ぶ
void ShapeShow(MenuEntry *e) { SetEntrySuffix(e, Cyan(FolderShapeName(FolderShapeNow()))); }
void ShapeMenu(MenuEntry *e) {
    constexpr int cols = 4, w = 68, h = 48, x0 = 24, y0 = 24;
    const int count = FolderShapeCount();
    const Color back(16, 16, 20), on(52, 56, 70);
    int at = FolderShapeNow();
    for (;;) {
        const sw::Input in = sw::Input::Poll();
        if (in.pressed & Key::B) return;
        if ((in.pressed & Key::DPadRight) && at + 1 < count) at++;
        if ((in.pressed & Key::DPadLeft) && at > 0) at--;
        if ((in.pressed & Key::DPadDown) && at + cols < count) at += cols;
        if ((in.pressed & Key::DPadUp) && at >= cols) at -= cols;
        bool done = (in.pressed & Key::A) != 0;
        for (int i = 0; in.tap && i < count; i++)
            if (sw::Rect{x0 + i % cols * w, y0 + i / cols * h, w, h}.Hit(in.tx, in.ty)) at = i, done = true;
        if (done) break;

        Renderer::SetTarget(TOP);
        Window::TopWindow.Draw("フォルダの形");
        Text("十字キー / タッチ: 選ぶ   A: 決定   B: やめる", 40, 200, 360);
        Renderer::SetTarget(BOTTOM);
        Window::BottomWindow.Draw();
        Renderer::DrawRect(22, 22, 276, 196, back, true);
        for (int i = 0; i < count; i++) {
            const int x = x0 + i % cols * w, y = y0 + i / cols * h;
            const Color &b = i == at ? on : back;
            if (i == at) {
                Renderer::DrawRect(x, y, w, h, on, true);
                Renderer::DrawRect(x, y, w, h, Color::White, false);
            }
            for (int dy = 0; dy < 15; dy++)
                for (int dx = 0; dx < 15;) {                       // 同じ濃さが続く所は 1 回で塗る
                    const int a = FolderShapeDot(i, dx, dy), from = dx;
                    while (dx < 15 && FolderShapeDot(i, dx, dy) == a) dx++;
                    const auto mix = [a](int f, int g) { return static_cast<u8>((f * a + g * (255 - a)) / 255); };
                    if (a) Renderer::DrawRect(x + 26 + from, y + 6 + dy, dx - from, 1, Color(mix(sFolder.r, b.r), mix(sFolder.g, b.g), mix(sFolder.b, b.b)), true);
                }
            const char *name = FolderShapeName(i);
            int ty = y + 27;
            Renderer::DrawSysString(name, x + (w - static_cast<int>(Renderer::GetTextSize(name))) / 2, ty, x + w, Color::White);
        }
        Renderer::EndFrame();
    }
    SetFolderShape(at);
    SetFolderColor(sFolder);
    ShapeShow(e);
    const u32 v = at;
    if (!WriteWords(kShapeFile, &v, 1)) MessageBox("エラー", "形の保存に失敗しました。")();
}

void TakeDefaults() {
    FwkSettings::SetThemeDefault();
    sFolder = kFolderDefault;
    for (u32 i = 0; i < kColors; i++)
        sColors[i] = InUse(i);
    SetFolderColor(sFolder);
}
void ResetAll(MenuEntry *) {
    if (!MessageBox("注意", "すべての色をリセットしますか？", DialogType::DialogYesNo)())
        return;
    TakeDefaults();
    SaveColors();
}

} // namespace

void GamingSpeedMenu(GamingUse use) {
    float &speed = sSpeed[static_cast<int>(use)], v = speed;
    if (Keyboard("虹色が変わる速さの倍率（0.1〜10）\n大きいほど速い（通常 1.0）").Open(v, speed) < 0)
        return;
    speed = v >= kSlow ? std::min(v, kFast) : kSlow;
    u32 raw[kUses];
    std::memcpy(raw, sSpeed, sizeof(raw));
    if (!WriteWords(kSpeedFile, raw, kUses))
        MessageBox("エラー", "速さの保存に失敗しました。")();
}

bool PickColor(Color &color) { return ColorPicker(color).Run(color); }

void LoadThemeColors() {
    File sh;
    u32 shape = 0;
    if (File::Open(sh, kShapeFile, File::READ) == 0 && sh.Read(&shape, 4) == 0) SetFolderShape(shape);
    TakeDefaults();
    File f;
    if (File::Open(f, kFile, File::READ) == 0) {
        u32 data[1 + kColors];
        if (f.GetSize() == sizeof(data) && f.Read(data, sizeof(data)) == 0 && data[0] == kMagic)
            for (u32 i = 0; i < kColors; i++)
                sColors[i] = Color(data[1 + i] | 0xFF);
        f.Close();
    }
    UseColors();
    File s;
    if (File::Open(s, kSpeedFile, File::READ) == 0) {
        float v[kUses] = {};
        const u32 size = (u32)s.GetSize();
        if (size <= sizeof(v) && s.Read(v, size) == 0)
            for (u32 i = 0; i < kUses; i++)
                if (v[i] >= kSlow && v[i] <= kFast) sSpeed[i] = v[i];
        s.Close();
    }
}

// 変わり続ける虹色。4 秒 ÷ 速さで 1 周し、隣どうしの色を混ぜてつなぐ
Color Rainbow(GamingUse use) {
    // メニュー: 色相環の順の 12 色。隣との見た目の差がそろうように選んである
    static const u8 menu[][3] = {{255, 70, 94},  {255, 123, 46}, {255, 187, 44}, {253, 246, 51}, {148, 240, 61}, {75, 229, 163},
                                 {70, 232, 250}, {74, 180, 255}, {80, 124, 255}, {122, 86, 255}, {202, 97, 248}, {254, 110, 203}};
    static const u8 entity[][3] = {{255, 60, 60},  {255, 150, 40},  {255, 235, 50},  {150, 240, 60},
                                   {70, 220, 255}, {80, 120, 255}, {175, 90, 255}, {255, 110, 200}};
    const bool isMenu = use == GamingUse::Menu;
    const u8 (*list)[3] = isMenu ? menu : entity;
    const u32 count = isMenu ? 12 : 8;
    const u64 lap = static_cast<u64>(SYSCLOCK_ARM11 * 4.0f / sSpeed[static_cast<int>(use)]);
    const u32 at = svcGetSystemTick() % lap * (count * 256) / lap, mix = at % 256;
    const u8 *a = list[at / 256], *b = list[(at / 256 + 1) % count];
    const auto part = [&](int i) { return u8((a[i] * (256 - mix) + b[i] * mix) / 256); };
    return Color(part(0), part(1), part(2));
}

void ThemeTick() {
    static bool was = false;
    const bool on = sGaming != nullptr && sGaming->IsActivated();
    if (on) {
        const Color c = Rainbow(GamingUse::Menu);
        for (u32 i = kText; i < kText + 3; i++)
            InUse(i) = c;
        InUse(kText + 3) = Color(c.r * 3 / 4, c.g * 3 / 4, c.b * 3 / 4);     // 選んでいない項目は少し暗く
        SetFolderColor(sFolder = InUse(kBorder) = c);
        GamingColor = &sFolder;
        SetIconGaming(&c);
    } else if (was) {
        GamingColor = nullptr;
        SetIconGaming(nullptr);
        UseColors();
    }
    was = on;
}

MenuFolder *MakeThemeFolder() {
    const auto add = [](MenuFolder *folder, const char *name, void (*change)(MenuEntry *)) { *folder += new MenuEntry(name, nullptr, change); };
    MenuFolder *all = new MenuFolder(kThemeFolder);

    MenuFolder *key = new MenuFolder("キーボード");
    add(key, "背景", Change<0>);
    add(key, "キー背景", Change<1>);
    add(key, "キー背景(押下時)", Change<2>);
    add(key, "キー文字", Change<3>);
    add(key, "キー文字(押下時)", Change<4>);
    add(key, "キー文字(無効時)", Change<5>);
    add(key, "カーソル", Change<6>);
    add(key, "入力", Change<7>);
    *all += key;

    MenuFolder *custom = new MenuFolder("カスタムキーボード");
    add(custom, "背景メイン", Change<8>);
    add(custom, "背景セカンダリ", Change<9>);
    add(custom, "背景ボーダー", Change<10>);
    add(custom, "キー背景", Change<11>);
    add(custom, "キー背景(押下時)", Change<12>);
    add(custom, "キー文字", Change<13>);
    add(custom, "キー文字(押下時)", Change<14>);
    add(custom, "スクロールバー背景", Change<15>);
    add(custom, "スクロールバーつまみ", Change<16>);
    *all += custom;

    add(all, "メインテキスト", Change<17>);
    add(all, "ウィンドウタイトル", Change<18>);
    add(all, "メニュー選択項目", Change<19>);
    add(all, "メニュー非選択項目", Change<20>);
    add(all, "背景メイン", Change<21>);
    add(all, "背景セカンダリ", Change<22>);
    add(all, "背景ボーダー", Change<23>);
    add(all, "フォルダ", Change<24>);
    sGaming = new MenuEntry("ゲーミング", [](MenuEntry *) {}, [](MenuEntry *) { GamingSpeedMenu(GamingUse::Menu); }, "速さは0.1〜10、小数も可");
    MenuEntry *reset = new MenuEntry("すべての色をリセット", nullptr, ResetAll);
    MenuEntry *shape = new MenuEntry("フォルダの形", nullptr, ShapeMenu);
    ShapeShow(shape);          // 作るのは最後。先に作ると番号がずれて、ゲーミングの ON が消える
    *all += shape;
    *all += sGaming;
    *all += reset;
    return all;
}

} // namespace SW
