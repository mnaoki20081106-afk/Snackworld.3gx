// 日本語キーボード（CTRPF の文字入力 = QWERTY レイアウトを置き換える）。フリック入力（Mana.3gx の tools/flick と同じ配置・動き）
//
// 操作
//   タッチ        : キーを押したまま上下左右にずらして離すと、その文字が入る。入力欄をタッチでカーソル移動、
//                   候補の欄をタッチで変換・候補選び。空白キーは左右フリックでカーソル移動
//   十字キー左右  : カーソル移動。A を押しながらだと範囲選択。変換中は前 / 次の文節へ
//   かなを打つと  : 候補の欄に変換の候補が並ぶ。タッチで選ぶ
//   X             : 変換。選んだ範囲、無ければ打ったばかりのかな（下線）、それも無ければカーソルの前のかなを
//                   文節に分けて変換する。押すたびに次の候補へ
//   L / R         : 変換中は文節を短く / 長くする、それ以外は面の切り替え（かな → カナ → 英字 → 記号 → 数字）
//   十字キー上下  : 変換中は前 / 次の候補、それ以外は先頭 / 末尾へ
//   A             : 変換を確定する
//   Y             : 1文字消す（選択中は選択範囲を消す）
//   B             : フリックを取り消す → 変換を取り消す → 選択を外す → 入力をやめる
//   START / 決定  : 決定
#include "CTRPluginFrameworkImpl/Menu/KeyboardImpl.hpp"
#include "CTRPluginFrameworkImpl/Preferences.hpp"
#include "CTRPluginFrameworkImpl/System/ProcessImpl.hpp"
#include "CTRPluginFrameworkImpl/System/SystemImpl.hpp"
#include "CTRPluginFrameworkImpl/Graphics/Icon.hpp"
#include "CTRPluginFrameworkImpl/Graphics/Window.hpp"
#include "CTRPluginFramework/Sound/SoundEngine.hpp"
#include "CTRPluginFramework/System/File.hpp"
#include "CTRPluginFramework/System/Touch.hpp"
#include "CTRPluginFramework/Utils/Utils.hpp"

#include "JpIme.hpp"
#include "JpKeyboard.hpp"

#include <algorithm>
#include <cstdlib>

namespace CTRPluginFramework
{
    using JpIme::U32;

    // 同じキーを続けてタップすると次の文字にするか（あ→い→う）。本体が設定する。無ければフリックのみ
    bool (*JpFlickTapCycle)(void) = nullptr;
    // 何ドット動かしたらフリックにするか。本体が設定する
    int JpFlickDistance = 12;

    namespace
    {
        enum Action
        {
            A_TEXT = 0,
            A_FLICK,    // value = フリックの番号（kFlick / 英字）
            A_BACKSPACE,
            A_CONVERT,
            A_CAPS,
            A_TAB,      // value = 面
            A_LEFT,
            A_RIGHT,
            A_SPACE,
            A_ENTER,
        };

        enum Face { F_KANA = 0, F_KATA, F_ABC, F_SYMBOL, F_NUMBER, F_COUNT };

        struct JKey
        {
            IntRect     rect;   // 枠。当たり判定はすき間の分だけ広い
            std::string label;
            std::string text;
            int         action;
            int         value;
        };

        // ------------------------------------------------------------------
        // フリックの表（Mana.3gx と同じ）: 中、左、上、右、下
        // ------------------------------------------------------------------
        enum Command : char32_t { C_CYCLE = 0xF001, C_DAKU, C_HANDAKU, C_SMALL, C_LEFT, C_RIGHT, C_SPACE, C_NUMBERS };
        struct Flick
        {
            char32_t        c[5];
            const char     *label, *hint;   // hint = キーの下の段に薄く出す
            const char32_t *taps;           // 続けてタップした時の順番
        };
        const Flick kFlick[] = {
            // 0: かな
            {{U'あ', U'い', U'う', U'え', U'お'}, "あ", nullptr, U"あいうえおぁぃぅぇぉ"},
            {{U'か', U'き', U'く', U'け', U'こ'}, "か", nullptr, U"かきくけこ"},
            {{U'さ', U'し', U'す', U'せ', U'そ'}, "さ", nullptr, U"さしすせそ"},
            {{U'た', U'ち', U'つ', U'て', U'と'}, "た", nullptr, U"たちつてとっ"},
            {{U'な', U'に', U'ぬ', U'ね', U'の'}, "な", nullptr, U"なにぬねの"},
            {{U'は', U'ひ', U'ふ', U'へ', U'ほ'}, "は", nullptr, U"はひふへほ"},
            {{U'ま', U'み', U'む', U'め', U'も'}, "ま", nullptr, U"まみむめも"},
            {{U'や', U'「', U'ゆ', U'」', U'よ'}, "や", nullptr, U"やゆよゃゅょ"},
            {{U'ら', U'り', U'る', U'れ', U'ろ'}, "ら", nullptr, U"らりるれろ"},
            {{U'わ', U'を', U'ん', U'ー', U'～'}, "わ", nullptr, U"わをんー"},
            {{U'、', U'。', U'？', U'！', U'…'}, "、。?!", nullptr, U"、。？！"},
            {{C_CYCLE, C_DAKU, C_SMALL, C_HANDAKU, 0}, "゛゜小", nullptr, nullptr},
            // 12: 数字
            {{U'1', U'☆', U'♪', U'→', 0}, "1", "☆♪→", nullptr},
            {{U'2', U'￥', U'#', U'@', 0}, "2", "￥#@", nullptr},
            {{U'3', U'%', U'&', U'\'', 0}, "3", "%&'", nullptr},
            {{U'4', U'○', U'*', U'・', 0}, "4", "○*・", nullptr},
            {{U'5', U'+', U'-', U'/', 0}, "5", "+-/", nullptr},
            {{U'6', U'<', U'=', U'>', 0}, "6", "<=>", nullptr},
            {{U'7', U'「', U'」', U':', 0}, "7", "「」:", nullptr},
            {{U'8', U'〒', U'※', U'★', 0}, "8", "〒※★", nullptr},
            {{U'9', U';', U'!', U'?', 0}, "9", ";!?", nullptr},
            {{U'(', U')', U'[', U']', 0}, "()[]", nullptr, nullptr},
            {{U'0', U'~', U'…', U'&', 0}, "0", "~…&", nullptr},
            {{U'.', U',', U'-', U'/', 0}, ".,-/", nullptr, nullptr},
            // 24: 命令
            {{C_SPACE, C_LEFT, 0, C_RIGHT, 0}, "空白", "← →", nullptr},
            {{C_NUMBERS, 0, 0, 0, 0}, "123", nullptr, nullptr},
        };
        const int kSpaceKey = 24, kNumKey = 25, kAbcKey = 26;   // kAbcKey から英字 26 個
        // 英字、上、下
        const char kAbc[26][3] = {
            {'q', '1', 0}, {'w', '2', 0}, {'e', '3', 0}, {'r', '4', 0}, {'t', '5', 0},
            {'y', '6', 0}, {'u', '7', 0}, {'i', '8', 0}, {'o', '9', 0}, {'p', '0', 0},
            {'a', '@', '-'}, {'s', '#', '+'}, {'d', '%', '='}, {'f', '*', '$'}, {'g', '&', 0},
            {'h', '"', 0}, {'j', '.', ','}, {'k', '!', 0}, {'l', '?', 0},
            {'z', '/', 0}, {'x', ':', 0}, {'c', ';', 0}, {'v', '(', 0}, {'b', ')', 0}, {'n', '_', 0}, {'m', '\'', 0}};

        // 濁点・半濁点・小文字の組（もと、濁点、半濁点、小文字）。カタカナは +0x60
        const char32_t kVariants[][4] = {
            {U'か', U'が', 0, 0}, {U'き', U'ぎ', 0, 0}, {U'く', U'ぐ', 0, 0}, {U'け', U'げ', 0, 0}, {U'こ', U'ご', 0, 0},
            {U'さ', U'ざ', 0, 0}, {U'し', U'じ', 0, 0}, {U'す', U'ず', 0, 0}, {U'せ', U'ぜ', 0, 0}, {U'そ', U'ぞ', 0, 0},
            {U'た', U'だ', 0, 0}, {U'ち', U'ぢ', 0, 0}, {U'つ', U'づ', 0, U'っ'}, {U'て', U'で', 0, 0}, {U'と', U'ど', 0, 0},
            {U'は', U'ば', U'ぱ', 0}, {U'ひ', U'び', U'ぴ', 0}, {U'ふ', U'ぶ', U'ぷ', 0}, {U'へ', U'べ', U'ぺ', 0}, {U'ほ', U'ぼ', U'ぽ', 0},
            {U'あ', 0, 0, U'ぁ'}, {U'い', 0, 0, U'ぃ'}, {U'う', U'ゔ', 0, U'ぅ'}, {U'え', 0, 0, U'ぇ'}, {U'お', 0, 0, U'ぉ'},
            {U'や', 0, 0, U'ゃ'}, {U'ゆ', 0, 0, U'ゅ'}, {U'よ', 0, 0, U'ょ'}, {U'わ', 0, 0, U'ゎ'},
        };

        // what（C_CYCLE / C_DAKU / C_HANDAKU / C_SMALL）で変えた文字。変えられなければ 0。もう一度押すと元に戻る
        char32_t Transform(char32_t c, char32_t what)
        {
            const char32_t h = JpIme::ToHira(c);
            for (const auto &t : kVariants)
            {
                if (h == 0 || (h != t[0] && h != t[1] && h != t[2] && h != t[3]))
                    continue;
                char32_t r;
                if (what == C_CYCLE)
                {
                    // つ・う は小文字が先（っ、ぅ）
                    const bool smallFirst = t[0] == U'つ' || t[0] == U'う';
                    char32_t order[4];
                    int n = 0, at = 0;
                    order[n++] = t[0];
                    if (smallFirst && t[3]) order[n++] = t[3];
                    if (t[1]) order[n++] = t[1];
                    if (t[2]) order[n++] = t[2];
                    if (!smallFirst && t[3]) order[n++] = t[3];
                    while (at < n - 1 && order[at] != h) at++;
                    r = order[at + 1 < n ? at + 1 : 0];
                }
                else
                {
                    r = t[what - C_CYCLE];
                    if (r == h) r = t[0];
                }
                return r != 0 && JpIme::IsKatakana(c) ? JpIme::ToKata(r) : r;
            }
            return 0;
        }

        const char *const kSymbol[5][12] = {
            {"！", "？", "＃", "＄", "％", "＆", "＊", "＠", "＋", "＝", "BS", ""},
            {"「", "」", "『", "』", "（", "）", "【", "】", "［", "］", "＜", "＞"},
            {"・", "…", "～", "ー", "―", "／", "＼", "｜", "：", "；", "、", "。"},
            {"←", "→", "↑", "↓", "○", "●", "◎", "△", "▲", "□", "■", "☆"},
            {"★", "♪", "※", "〒", "°", "±", "×", "÷", "￥", "＿", "＾", "全空"},
        };

        // 画面の配置。CTRPF の元のキーボードと同じ (20,20)-(300,220) の中だけに描く
        // （外に描くと、キーボードを閉じたあとメニューの外側に残ってしまう）
        const IntRect kArea(20, 20, 280, 200);
        const int kBoxX = 20,   kBoxW = 280;
        const int kInputY = 20, kInputH = 18;
        const int kClearW = 26;                                         // 検索の時だけ、入力欄の右に「消す」ボタン
        const int kCandY = 38,  kCandH = 29;
        const int kKeyX = 20,   kKeyY = 68, kKeyW = 56, kKeyH = 38;     // フリックのキー（5列 × 4段）
        const int kSymW = 23,   kSymH = 25;                             // 記号の面（12列 × 5段 + 下の段）

        class DictReader : public JpIme::Reader
        {
        public:
            bool Open(void)
            {
                if (_tried)
                    return _ok;
                _tried = true;
                // 3gx と同じ場所（作業ディレクトリ）→ 絶対パスの順に探す
                static const char *const kPaths[] = {
                    "kanji-list.txt",
                    "/luma/plugins/00040000001C1800/kanji-list.txt",
                };
                for (const char *path : kPaths)
                {
                    int r = File::Open(_file, path, File::READ);
                    if (r == File::OPResult::SUCCESS)
                    {
                        _ok = true;
                        _size = static_cast<unsigned>(_file.GetSize());
                        _status = Utils::Format("変換辞書: %s (%uKB)", path, _size / 1024);
                        if (_size == 0)
                        {
                            _ok = false;
                            _status = "変換辞書: kanji-list.txt が空です";
                        }
                        return _ok;
                    }
                    _openError = r;
                }
                _status = Utils::Format("変換辞書: kanji-list.txt が見つかりません (%08X)\n「3gxを更新」で取得してください", (unsigned)_openError);
                return false;
            }
            unsigned Size(void) override { return _size; }
            unsigned ReadAt(unsigned off, char *buf, unsigned len) override
            {
                if (off >= _size)
                    return 0;
                if (len > _size - off)
                    len = _size - off;
                int r = _file.Seek(off, File::SET);
                if (r == 0)
                    r = _file.Read(buf, len);
                if (r != 0)
                {
                    if (_readErrors++ == 0)
                        _status = Utils::Format("変換辞書: 読み込みエラー %08X (位置 %u)", (unsigned)r, off);
                    return 0;
                }
                return len;
            }
            bool IsOk(void) const { return _ok && _readErrors == 0; }
            const std::string &Status(void) const { return _status; }

        private:
            File        _file;
            unsigned    _size{0};
            bool        _tried{false};
            bool        _ok{false};
            int         _openError{0};
            unsigned    _readErrors{0};
            std::string _status{"変換辞書: まだ開いていません"};
        };

        int TextWidth(const std::string &s)
        {
            return static_cast<int>(Renderer::GetTextSize(s.c_str()));
        }

        void DrawCentered(const std::string &s, const IntRect &r, const Color &c)
        {
            int w = TextWidth(s);
            int x = r.leftTop.x + (r.size.x - w) / 2;
            int y = r.leftTop.y + (r.size.y - 16) / 2;
            Renderer::DrawSysString(s.c_str(), x, y, r.leftTop.x + r.size.x, c);
        }
    }

    class JpKeyboardUi
    {
    public:
        explicit JpKeyboardUi(KeyboardImpl &kb, JpSearch *search = nullptr) : _kb(kb), _search(search), _inputW(search ? kBoxW - kClearW : kBoxW)
        {
            _text = JpIme::Decode(kb._userInput);
            _cursor = _text.size();
            if (_search != nullptr)     // 前に打ったかなの続きから。もう一度変換の候補を出す
                for (_compStart = _compEnd = _cursor; _compStart > 0 && JpIme::IsKana(_text[_compStart - 1]);)
                    _compStart--;
            _BuildKeys();
            _dict.Open();
        }

        int Run(void)
        {
            Event           event;
            EventManager    manager(EventManager::EventGroups::GROUP_KEYS | EventManager::EventGroups::GROUP_TOUCH);

            while (true)
            {
                while (manager.PollEvent(event))
                {
                    int ret = _OnEvent(event);
                    if (ret != 1)
                        return ret;
                }
                _OnFrame();
                if (_kb.DisplayTopScreen)
                    _RenderTop();
                _RenderBottom();
                Renderer::EndFrame();

                if (_done)
                {
                    _kb._userInput = JpIme::Encode(_text);
                    if (_kb._compare != nullptr && !_kb._compare(static_cast<void *>(&_kb._userInput), _kb._error))
                    {
                        _showError = true;
                        _done = false;
                        continue;
                    }
                    return 0;
                }
                if (SystemImpl::IsSleeping())
                    return -2;
            }
        }

        bool UsedA(void) const { return _searchA; }

    private:
        KeyboardImpl       &_kb;
        JpSearch           *_search;            // 検索の結果（nullptr = ふつうの文字入力）
        const int           _inputW;
        U32                 _searched;          // 絞り込んだ時の文字、変換の候補があったか
        bool                _searchedLive{false}, _searchedOnce{false};
        bool                _searchA{false};    // A で終わった（決定キーではなく）
        U32                 _text;
        size_t              _cursor{0};
        int                 _anchor{-1};     // 選択の起点（-1 = 選択なし）
        bool                _aHeld{false};
        int                 _tab{F_KANA};
        bool                _caps{false};
        bool                _done{false};
        bool                _showError{false};
        std::vector<JKey>   _keys;
        int                 _pressedKey{-1};
        // フリック中のキー
        bool                _flicking{false};
        int                 _flickDir{0};       // 0 中 1 左 2 上 3 右 4 下
        int                 _flickX{0}, _flickY{0};
        // 直前のタップ（続けてタップで次の文字）
        int                 _tapId{-1}, _tapAt{0};
        size_t              _tapPos{0};
        Clock               _tapClock;

        Clock               _bsClock;
        bool                _bsRepeat{false};
        Clock               _blink;
        size_t              _viewStart{0};

        // 十字キーの押しっぱなし
        Key                 _repeatKey{(Key)0};
        Clock               _repeatClock;
        bool                _repeating{false};

        // 変換
        bool                _converting{false};
        size_t              _convStart{0};
        size_t              _convLen{0};
        U32                 _convReading;
        std::vector<JpIme::Segment> _segs;
        size_t              _seg{0};            // 選んでいる文節
        int                 _candScroll{0};
        DictReader          _dict;
        JpIme::Dict         _ime;
        // 打ったばかりで、まだ変換も確定もしていないかな（_compStart から _compEnd の前まで。同じなら無し）
        size_t              _compStart{0}, _compEnd{0};
        // 打っている間に出す候補。_liveText = 調べたかな、_liveSegs = その文節（まだなら空）
        U32                 _liveText;
        std::vector<JpIme::Segment> _liveSegs;
        Clock               _liveClock;

        // ------------------------------------------------------------------
        // キーの組み立て
        // ------------------------------------------------------------------
        void _AddKey(int x, int y, int w, int h, const std::string &label, int action, int value = 0, const std::string &text = "")
        {
            _keys.push_back({IntRect(x + 1, y + 1, w - 2, h - 2), label, text, action, value});
        }
        void _AddFlick(int x, int y, int w, int h, int id) { _AddKey(x, y, w, h, "", A_FLICK, id); }

        // かな・カナ・数字の面
        void _BuildTwelve(int first, int cornerAction, const char *cornerLabel, int cornerValue, int tab, const char *tabLabel)
        {
            static const u8 grid[2][12] = {{0, 1, 2, 3, 4, 5, 6, 7, 8, 11, 9, 10}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};
            for (int i = 0; i < 12; i++)
                _AddFlick(kKeyX + kKeyW * (1 + i % 3), kKeyY + kKeyH * (i / 3), kKeyW, kKeyH, first + grid[first != 0][i]);
            _AddKey(kKeyX, kKeyY, kKeyW, kKeyH, "記号", A_TAB, F_SYMBOL);
            _AddKey(kKeyX, kKeyY + 3 * kKeyH, kKeyW / 2, kKeyH, cornerLabel, cornerAction, cornerValue);
            _AddKey(kKeyX + kKeyW / 2, kKeyY + 3 * kKeyH, kKeyW / 2, kKeyH, tabLabel, A_TAB, tab);
            _AddKey(kKeyX + 4 * kKeyW, kKeyY, kKeyW, kKeyH, "←消", A_BACKSPACE);
            _AddFlick(kKeyX + 4 * kKeyW, kKeyY + kKeyH, kKeyW, kKeyH, kSpaceKey);
            _AddKey(kKeyX + 4 * kKeyW, kKeyY + 2 * kKeyH, kKeyW, 2 * kKeyH, "決定", A_ENTER);
        }

        void _BuildLetters(void)
        {
            const int x0 = kKeyX, y0 = kKeyY, h = kKeyH;
            for (int i = 0; i < 26; i++)
            {
                const int row = i < 10 ? 0 : i < 19 ? 1 : 2;
                const int x = row == 0 ? x0 + 28 * i : row == 1 ? x0 + 14 + 28 * (i - 10) : x0 + 42 + 28 * (i - 19);
                _AddFlick(x, y0 + h * row, 28, h, kAbcKey + i);
            }
            _AddKey(x0, y0 + 2 * h, 42, h, "Aa", A_CAPS);
            _AddKey(x0 + 238, y0 + 2 * h, 42, h, "←消", A_BACKSPACE);
            _AddKey(x0, y0 + 3 * h, 42, h, "あA", A_TAB, F_KANA);
            _AddFlick(x0 + 42, y0 + 3 * h, 42, h, kNumKey);
            _AddKey(x0 + 84, y0 + 3 * h, 42, h, "記号", A_TAB, F_SYMBOL);
            _AddFlick(x0 + 126, y0 + 3 * h, 98, h, kSpaceKey);
            _AddKey(x0 + 224, y0 + 3 * h, 56, h, "決定", A_ENTER);
        }

        // 記号の面は一覧から押すだけ
        void _BuildSymbols(void)
        {
            for (int row = 0; row < 5; row++)
                for (int col = 0; col < 12; col++)
                {
                    const std::string label = kSymbol[row][col];
                    const int x = kKeyX + 2 + col * kSymW, y = kKeyY + row * kSymH;
                    if (label == "BS")
                        _AddKey(x, y, kSymW * 2, kSymH, "←消", A_BACKSPACE);
                    else if (label == "全空")
                        _AddKey(x, y, kSymW, kSymH, "空", A_TEXT, 0, "　");
                    else if (!label.empty())
                        _AddKey(x, y, kSymW, kSymH, label, A_TEXT, 0, label);
                }
            static const struct { const char *label; int w, action, value; } bar[] = {
                {"かな", 40, A_TAB, F_KANA}, {"カナ", 40, A_TAB, F_KATA}, {"ABC", 40, A_TAB, F_ABC}, {"123", 40, A_TAB, F_NUMBER},
                {"←", 26, A_LEFT, 0}, {"→", 26, A_RIGHT, 0}, {"空白", 34, A_SPACE, 0}, {"決定", 34, A_ENTER, 0}};
            int x = kKeyX;
            for (const auto &b : bar)
            {
                _AddKey(x, kKeyY + 5 * kSymH, b.w, 27, b.label, b.action, b.value);
                x += b.w;
            }
        }

        void _BuildKeys(void)
        {
            _keys.clear();
            _pressedKey = -1;
            _flicking = false;
            switch (_tab)
            {
            case F_ABC:    _BuildLetters(); break;
            case F_SYMBOL: _BuildSymbols(); break;
            case F_NUMBER:
                _BuildTwelve(12, A_TAB, "カナ", F_KATA, F_ABC, "ABC");
                _AddKey(kKeyX, kKeyY + kKeyH, kKeyW, 2 * kKeyH, "かな", A_TAB, F_KANA);
                break;
            default:
                _BuildTwelve(0, A_CONVERT, "変換", 0, _tab == F_KATA ? F_KANA : F_KATA, _tab == F_KATA ? "かな" : "カナ");
                _AddFlick(kKeyX, kKeyY + kKeyH, kKeyW, kKeyH, kNumKey);
                _AddKey(kKeyX, kKeyY + 2 * kKeyH, kKeyW, kKeyH, "あA", A_TAB, F_ABC);
            }
        }

        // ------------------------------------------------------------------
        // フリック
        // ------------------------------------------------------------------
        void _Letters(int id, char32_t c[5]) const
        {
            if (id < kAbcKey)
            {
                for (int i = 0; i < 5; i++)
                    c[i] = _tab == F_KATA && id < 12 && JpIme::IsHiragana(kFlick[id].c[i]) ? JpIme::ToKata(kFlick[id].c[i]) : kFlick[id].c[i];
                return;
            }
            const char *a = kAbc[id - kAbcKey];
            c[0] = _caps ? a[0] - 'a' + 'A' : a[0];
            c[1] = c[3] = 0;
            c[2] = a[1];
            c[4] = a[2];
        }

        static void _Sound(SoundEngine::Event e) { SoundEngine::PlayMenuSound(e); }

        void _BeginFlick(int x, int y)
        {
            _flicking = true;
            _flickDir = 0;
            _flickX = x;
            _flickY = y;
        }

        void _MoveFlick(int x, int y)
        {
            const int dx = x - _flickX, dy = y - _flickY, ax = std::abs(dx), ay = std::abs(dy);
            _flickDir = ax < JpFlickDistance && ay < JpFlickDistance ? 0 : ax >= ay ? (dx < 0 ? 1 : 3) : (dy < 0 ? 2 : 4);
        }

        void _CancelFlick(void)
        {
            _flicking = false;
            _pressedKey = -1;
            _Sound(SoundEngine::Event::CANCEL);
        }

        // 続けてタップした時、直前に入れた文字を次の文字に替える
        bool _TapNext(int id, int &at)
        {
            const char32_t *t = kFlick[id].taps;
            at = 0;
            if (_tapId != id || _tapPos != _cursor || _cursor == 0 || _converting || _HasSelection() || _tapClock.HasTimePassed(Milliseconds(1200)))
                return false;
            const bool kata = _tab == F_KATA;
            const int next = t[_tapAt + 1] ? _tapAt + 1 : 0;
            auto face = [kata](char32_t c) { return kata && JpIme::IsHiragana(c) ? JpIme::ToKata(c) : c; };
            if (_text[_cursor - 1] != face(t[_tapAt]))
                return false;
            _text[_cursor - 1] = face(t[next]);
            _showError = false;
            at = next;
            return true;
        }

        void _FinishFlick(void)
        {
            const int id = _keys[_pressedKey].value;
            char32_t c[5];
            _Letters(id, c);
            const char32_t ch = c[_flickDir] ? c[_flickDir] : c[0];
            const bool center = ch == c[0];
            _flicking = false;
            _pressedKey = -1;

            bool ok = true;
            int tapAt = -1;
            switch (ch)
            {
            case C_CYCLE: case C_DAKU: case C_HANDAKU: case C_SMALL: ok = _ModifyPrev(ch); break;
            case C_LEFT:    _MoveCursor(-1); break;
            case C_RIGHT:   _MoveCursor(1); break;
            case C_SPACE:   ok = _Insert(U" "); break;
            case C_NUMBERS: _tab = F_NUMBER; _BuildKeys(); break;
            default:
                if (center && id < 11 && JpFlickTapCycle != nullptr && JpFlickTapCycle())
                {
                    if (_TapNext(id, tapAt))
                        break;
                }
                ok = _Insert(U32(1, ch));
            }
            _tapId = ok && tapAt >= 0 ? id : -1;
            _tapAt = tapAt;
            _tapPos = _cursor;
            _tapClock.Restart();
            _Sound(ok ? SoundEngine::Event::DESELECT : SoundEngine::Event::CANCEL);
        }

        // ------------------------------------------------------------------
        // 編集
        // ------------------------------------------------------------------
        bool _HasSelection(void) const { return _anchor >= 0 && static_cast<size_t>(_anchor) != _cursor; }
        size_t _SelStart(void) const { return std::min(static_cast<size_t>(_anchor), _cursor); }
        size_t _SelEnd(void) const { return std::max(static_cast<size_t>(_anchor), _cursor); }

        // 変換を確定する（文字はもう _text に入っている）
        void _Commit(void)
        {
            if (_converting)
                _EndComp();
            _converting = false;
            _segs.clear();
        }
        bool _HasComp(void) const { return _compEnd > _compStart && _compEnd <= _text.size() && _cursor == _compEnd; }
        void _EndComp(void) { _compStart = _compEnd = 0; }
        void _ClearSelection(void) { if (!_aHeld) _anchor = -1; }

        void _DeleteSelection(void)
        {
            size_t s = _SelStart(), e = _SelEnd();
            _text.erase(s, e - s);
            _cursor = s;
            _anchor = _aHeld ? static_cast<int>(_cursor) : -1;
            _EndComp();
        }

        bool _Insert(const U32 &s)
        {
            _Commit();
            if (_HasSelection())
                _DeleteSelection();
            _anchor = -1;
            if (_kb._max && _text.size() + s.size() > _kb._max)
                return false;
            const bool more = _HasComp();
            _text.insert(_cursor, s);
            if (!std::all_of(s.begin(), s.end(), JpIme::IsKana))
                _EndComp();
            else
            {
                if (!more)
                    _compStart = _cursor;
                _compEnd = _cursor + s.size();
            }
            _cursor += s.size();
            _showError = false;
            return true;
        }

        void _Backspace(void)
        {
            _Commit();
            if (_HasSelection())
            {
                _DeleteSelection();
                return;
            }
            _anchor = -1;
            if (_cursor == 0)
                return;
            if (_HasComp())
                _compEnd--;
            else
                _EndComp();
            _text.erase(_cursor - 1, 1);
            _cursor--;
            _showError = false;
        }

        // 入力を全部消す
        void _ClearText(void)
        {
            _Commit();
            _EndComp();
            _anchor = -1;
            _text.clear();
            _cursor = _viewStart = 0;
            _Sound(SoundEngine::Event::DESELECT);
        }

        // カーソルの前の1文字に濁点・半濁点・小文字を付け外しする
        bool _ModifyPrev(char32_t what)
        {
            _Commit();
            _anchor = -1;
            const char32_t r = _cursor == 0 ? 0 : Transform(_text[_cursor - 1], what);
            if (r == 0)
                return false;
            _text[_cursor - 1] = r;
            _showError = false;
            return true;
        }

        void _MoveCursor(int delta)
        {
            if (_converting)
                _Commit();
            _EndComp();
            if (!_aHeld)
                _anchor = -1;
            if (delta < 0 && _cursor > 0) _cursor--;
            else if (delta > 0 && _cursor < _text.size()) _cursor++;
        }

        // ------------------------------------------------------------------
        // 変換
        // ------------------------------------------------------------------
        // 実機のフォントに字の形が無い漢字は、画面に出ない（「?」になる）ので候補に入れない
        static bool _HasGlyphs(const U32 &s)
        {
            return std::all_of(s.begin(), s.end(), [](char32_t c) { return fontGlyphIndexFromCodePoint(nullptr, c) != 0xFFFF; });
        }

        // 打っている間は最初の文節の候補（まだ選んでいないので番号は -1）
        const std::vector<U32> &_Cands(void) const { return _converting ? _segs[_seg].cands : _liveSegs[0].cands; }
        int _CandIndex(void) const { return _converting ? _segs[_seg].index : -1; }

        U32 _CompText(void) const { return _HasComp() && !_HasSelection() ? _text.substr(_compStart, _compEnd - _compStart) : U32(); }
        bool _HasLive(void) const { return !_converting && !_liveSegs.empty() && _CompText() == _liveText; }

        std::vector<JpIme::Segment> _Segments(const U32 &reading)
        {
            _ime.SetReader(_dict.Open() ? &_dict : nullptr);
            std::vector<JpIme::Segment> v = JpIme::Split(_ime, reading);
            for (JpIme::Segment &g : v)
                _FillSegment(g);
            return v;
        }

        static constexpr size_t kMaxLive = 24;   // これより長いかなは、打っている間は調べない

        // 打つ手が止まったら候補を調べる（SD カードを読むので、続けて打っている間は調べない）
        void _UpdateLive(void)
        {
            if (_converting || _flicking)
                return;
            const U32 now = _CompText();
            if (now != _liveText)
            {
                _liveText = now;
                _liveSegs.clear();
                _candScroll = 0;
                _liveClock.Restart();
            }
            else if (!now.empty() && now.size() <= kMaxLive && _liveSegs.empty() && _dict.IsOk() && _liveClock.HasTimePassed(Milliseconds(80)))
                _liveSegs = _Segments(now);
        }

        // 文節の今の候補を並べて、入力欄に書く
        void _WriteSegments(void)
        {
            U32 all;
            for (const JpIme::Segment &g : _segs)
                all += g.Text();
            _text.replace(_convStart, _convLen, all);
            _convLen = all.size();
            _cursor = _convStart + _convLen;
            _anchor = -1;
        }

        void _FillSegment(JpIme::Segment &g)
        {
            JpIme::Fill(_ime, g, _HasGlyphs);
        }

        // 入れられる文字数を超える候補は飛ばす
        bool _Fits(void) const
        {
            size_t n = _text.size() - _convLen;
            for (const JpIme::Segment &g : _segs)
                n += g.Text().size();
            return !_kb._max || n <= _kb._max || n <= _text.size() - _convLen + _convReading.size();
        }

        void _ApplyCandidate(int index)
        {
            JpIme::Segment &g = _segs[_seg];
            const int n = static_cast<int>(g.cands.size()), step = index < g.index ? -1 : 1;
            for (int tries = 0; tries < n; tries++, index += step)
            {
                g.index = ((index % n) + n) % n;
                if (_Fits())
                    break;
            }
            _WriteSegments();
        }

        void _StartConvert(void)
        {
            if (_converting)
            {
                _ApplyCandidate(_CandIndex() + 1);
                return;
            }
            size_t s, e;
            if (_HasSelection())
            {
                s = _SelStart();
                e = _SelEnd();
            }
            else if (_HasComp())
            {
                s = _compStart;
                e = _compEnd;
            }
            else
            {
                // カーソルの前の、同じ種類（ひらがなかカタカナ）のかなの並び
                e = _cursor;
                s = e;
                bool hira = false, kata = false;
                while (s > 0 && JpIme::IsKana(_text[s - 1]))
                {
                    hira = hira || JpIme::IsHiragana(_text[s - 1]);
                    kata = kata || JpIme::IsKatakana(_text[s - 1]);
                    if (hira && kata)
                        break;
                    s--;
                }
            }
            if (s >= e)
                return;

            _convReading = _text.substr(s, e - s);
            _segs = _HasLive() && _convReading == _liveText ? _liveSegs : _Segments(_convReading);
            if (_segs.empty())
                return;
            _convStart = s;
            _convLen = e - s;
            _converting = true;
            _seg = 0;
            _candScroll = 0;
            _ApplyCandidate(0);
        }

        // 前 / 次の文節へ。端では確定してカーソルを動かす
        void _MoveSegment(int delta)
        {
            if (delta < 0 ? _seg == 0 : _seg + 1 >= _segs.size())
            {
                _MoveCursor(delta);
                return;
            }
            _seg += delta;
            _candScroll = 0;
        }

        // 選んでいる文節を 1 文字短く / 長くする。その後ろは分け直す
        void _ResizeSegment(int delta)
        {
            U32 rest;
            for (size_t i = _seg; i < _segs.size(); i++)
                rest += _segs[i].reading;
            const size_t len = _segs[_seg].reading.size() + delta;
            if (len == 0 || len > rest.size())
                return;
            _segs.resize(_seg);
            _segs.push_back(JpIme::One(_ime, rest.substr(0, len)));
            _FillSegment(_segs.back());
            if (len < rest.size())
                for (JpIme::Segment &g : JpIme::Split(_ime, rest.substr(len)))
                {
                    _FillSegment(g);
                    _segs.push_back(g);
                }
            _candScroll = 0;
            _ApplyCandidate(0);
        }

        // 打ったかなに戻す。続けて打つことも、もう一度変換することもできる
        void _CancelConvert(void)
        {
            _text.replace(_convStart, _convLen, _convReading);
            _cursor = _convStart + _convReading.size();
            _Commit();
            _compStart = _convStart;
            _compEnd = _cursor;
        }

        // ------------------------------------------------------------------
        // 入力
        // ------------------------------------------------------------------
        // 入力が変わったら結果を絞り込む。変換していないかなは、変換の候補でも探す（たからばこ → 宝箱）
        void _UpdateSearch(void)
        {
            if (_search == nullptr)
                return;
            const bool live = _HasLive() && _liveText.size() >= 2;
            if (_searchedOnce && _searched == _text && (_searchedLive || !live))   // カーソルを動かしただけでは変えない
                return;
            const size_t comp = _CompText().size();
            const bool waiting = !live && !_converting && _dict.IsOk() && comp >= 2 && comp <= kMaxLive;
            std::vector<U32> words(1, _text);
            if (live)
            {
                const U32 head = _text.substr(0, _compStart), tail = _text.substr(_compEnd);
                for (size_t i = 0; i < _liveSegs.size(); i++)
                    for (size_t c = 0; c < _liveSegs[i].cands.size() && c < 24 && words.size() < 64; c++)
                    {
                        U32 w = head;
                        for (size_t k = 0; k < _liveSegs.size(); k++)
                            w += k == i ? _liveSegs[k].cands[c] : _liveSegs[k].cands[0];
                        words.push_back(w + tail);
                    }
            }
            _search->Filter(words, waiting);
            _searched = _text;
            _searchedLive = live;
            _searchedOnce = true;
        }

        void _DoKey(const JKey &k)
        {
            switch (k.action)
            {
            case A_TEXT:       _Insert(JpIme::Decode(k.text)); break;
            case A_BACKSPACE:  _Backspace(); break;
            case A_CONVERT:    _StartConvert(); break;
            case A_CAPS:       _caps = !_caps; _BuildKeys(); break;
            case A_TAB:        _tab = k.value; _BuildKeys(); break;
            case A_LEFT:       _MoveCursor(-1); break;
            case A_RIGHT:      _MoveCursor(1); break;
            case A_SPACE:      _Insert(U" "); break;
            case A_ENTER:      _Commit(); _done = true; break;
            }
        }

        // 入力欄・候補欄のタッチ
        void _TouchInput(int x)
        {
            _Commit();
            _EndComp();
            _anchor = -1;
            int pos = kBoxX + 3;
            size_t i = _viewStart;
            for (; i < _text.size(); i++)
            {
                int w = TextWidth(JpIme::Encode(_text[i]));
                if (x < pos + w / 2)
                    break;
                pos += w;
            }
            _cursor = i;
        }

        // 候補の枠の幅（欄より長い候補は欄いっぱいまで）
        int _CandWidth(int i) const { return std::min(TextWidth(JpIme::Encode(_Cands()[i])) + 10, kBoxW - 4); }

        void _TouchCandidate(int x)
        {
            if (!_converting && !_HasLive())
            {
                _StartConvert();
                return;
            }
            int pos = kBoxX + 2;
            for (int i = _candScroll; i < static_cast<int>(_Cands().size()); i++)
            {
                int w = _CandWidth(i);
                if (x >= pos && x < pos + w)
                {
                    const int scroll = _candScroll;
                    if (!_converting)
                        _StartConvert();
                    _candScroll = scroll;
                    _ApplyCandidate(i);
                    return;
                }
                pos += w + 2;
                if (pos > kBoxX + kBoxW)
                    return;
            }
        }

        void _OnKeyReleased(Key key)
        {
            if (key == Key::A)
            {
                _aHeld = false;
                if (_anchor >= 0 && static_cast<size_t>(_anchor) == _cursor)
                    _anchor = -1;
            }
            if (key == _repeatKey)
                _repeatKey = (Key)0;
        }

        // 1 = 続ける、0 = 決定、-1 = やめる
        int _OnEvent(Event &event)
        {
            if (_flicking)   // キーを押している間は、ほかの操作を受け付けない
            {
                if (event.type == Event::TouchMoved) _MoveFlick(event.touch.x, event.touch.y);
                else if (event.type == Event::TouchEnded) _FinishFlick();
                else if (event.type == Event::KeyPressed && event.key.code == Key::B) _CancelFlick();
                else if (event.type == Event::KeyReleased) _OnKeyReleased(event.key.code);
                return 1;
            }
            if (event.type == Event::KeyPressed && _search != nullptr && !_converting)
            {
                const Key key = event.key.code;
                if (key == Key::A)
                {
                    _UpdateSearch();
                    _searchA = _done = _search->CanUse();
                    return 1;
                }
                if (key == Key::DPadUp || key == Key::DPadDown)
                {
                    _search->Move(key == Key::DPadUp ? -1 : 1);
                    _repeatKey = key;
                    _repeating = false;
                    _repeatClock.Restart();
                    return 1;
                }
            }
            if (event.type == Event::KeyPressed)
            {
                Key key = event.key.code;
                switch (key)
                {
                case Key::A:
                    _Commit();
                    _EndComp();
                    if (_search != nullptr)
                        break;
                    _aHeld = true;
                    _anchor = static_cast<int>(_cursor);
                    break;
                case Key::B:
                    if (_converting) _CancelConvert();
                    else if (_HasSelection()) _anchor = -1;
                    else if (_kb._canAbort) return -1;
                    break;
                case Key::X:
                    _StartConvert();
                    break;
                case Key::Y:
                    _Backspace();
                    break;
                case Key::Start:
                    _Commit();
                    _done = true;
                    break;
                case Key::L:
                    if (_converting) _ResizeSegment(-1);
                    else { _tab = (_tab + F_COUNT - 1) % F_COUNT; _BuildKeys(); }
                    break;
                case Key::R:
                    if (_converting) _ResizeSegment(1);
                    else { _tab = (_tab + 1) % F_COUNT; _BuildKeys(); }
                    break;
                case Key::DPadUp:
                    if (_converting) _ApplyCandidate(_CandIndex() - 1);
                    else { if (!_aHeld) _anchor = -1; _cursor = 0; _EndComp(); }
                    break;
                case Key::DPadDown:
                    if (_converting) _ApplyCandidate(_CandIndex() + 1);
                    else { if (!_aHeld) _anchor = -1; _cursor = _text.size(); _EndComp(); }
                    break;
                case Key::DPadLeft:
                case Key::DPadRight:
                    if (_converting)
                    {
                        _MoveSegment(key == Key::DPadLeft ? -1 : 1);
                        break;   // 押しっぱなしでは動かさない
                    }
                    _MoveCursor(key == Key::DPadLeft ? -1 : 1);
                    _repeatKey = key;
                    _repeating = false;
                    _repeatClock.Restart();
                    break;
                default:
                    break;
                }
                _blink.Restart();
            }
            else if (event.type == Event::KeyReleased)
            {
                _OnKeyReleased(event.key.code);
            }
            else if (event.type == Event::TouchBegan)
            {
                int x = event.touch.x, y = event.touch.y;
                if (y >= kInputY && y < kInputY + kInputH && x >= kBoxX + _inputW)
                {
                    if (_search != nullptr)
                        _ClearText();
                }
                else if (y >= kInputY && y < kInputY + kInputH)
                    _TouchInput(x);
                else if (y >= kCandY && y < kCandY + kCandH)
                    _TouchCandidate(x);
                else
                {
                    for (size_t i = 0; i < _keys.size(); i++)
                    {
                        const IntRect &r = _keys[i].rect;   // すき間も含める
                        if (x >= r.leftTop.x - 1 && x <= r.leftTop.x + r.size.x && y >= r.leftTop.y - 1 && y <= r.leftTop.y + r.size.y)
                        {
                            _pressedKey = static_cast<int>(i);
                            JKey k = _keys[i]; // _BuildKeys で作り直されることがあるのでコピー
                            _Sound(k.action == A_ENTER ? SoundEngine::Event::ACCEPT : SoundEngine::Event::SELECT);
                            if (k.action == A_FLICK)
                            {
                                _BeginFlick(x, y);
                                break;
                            }
                            _DoKey(k);
                            if (k.action == A_BACKSPACE)
                            {
                                _bsClock.Restart();
                                _bsRepeat = false;
                            }
                            break;
                        }
                    }
                }
                _blink.Restart();
            }
            else if (event.type == Event::TouchEnded)
            {
                _pressedKey = -1;
            }
            return 1;
        }

        void _OnFrame(void)
        {
            // 離したイベントが来なかった時（HOME メニューの後など）
            if (_flicking && !Touch::IsDown())
                _FinishFlick();
            // 十字キーの押しっぱなし
            if (!_flicking && _repeatKey != (Key)0)
            {
                Time wait = _repeating ? Milliseconds(70) : Milliseconds(400);
                if (_repeatClock.HasTimePassed(wait))
                {
                    if (_repeatKey == Key::DPadUp || _repeatKey == Key::DPadDown)
                        _search->Move(_repeatKey == Key::DPadUp ? -1 : 1);
                    else
                        _MoveCursor(_repeatKey == Key::DPadLeft ? -1 : 1);
                    _repeating = true;
                    _repeatClock.Restart();
                    _blink.Restart();
                }
            }
            _UpdateLive();
            _UpdateSearch();
            // 削除キーの押しっぱなし
            if (_pressedKey >= 0 && _pressedKey < static_cast<int>(_keys.size())
                && _keys[_pressedKey].action == A_BACKSPACE && Touch::IsDown())
            {
                Time wait = _bsRepeat ? Milliseconds(60) : Milliseconds(450);
                if (_bsClock.HasTimePassed(wait))
                {
                    _Backspace();
                    _bsRepeat = true;
                    _bsClock.Restart();
                }
            }
            if (_blink.HasTimePassed(Seconds(1.f)))
                _blink.Restart();
        }

        // ------------------------------------------------------------------
        // 描画
        // ------------------------------------------------------------------
        void _RenderTop(void)
        {
            static IntRect  background(30, 20, 340, 200);
            int posX = background.leftTop.x + 5;
            int posY = background.leftTop.y + 5;
            int maxX = background.leftTop.x + background.size.x;

            Renderer::SetTarget(TOP);
            if (_search != nullptr)
            {
                _search->RenderTop();
                return;
            }
            Window::TopWindow.Draw();

            const Color &text = Preferences::Settings.MainTextColor;
            if (!_kb._text.empty())
            {
                Renderer::DrawSysStringReturn(reinterpret_cast<const u8 *>(_kb._text.c_str()), posX, posY, maxX, text, 120);
                posY += 4;
            }
            std::string preview = JpIme::Encode(_text);
            if (!preview.empty())
                Renderer::DrawSysStringReturn(reinterpret_cast<const u8 *>(preview.c_str()), posX, posY, maxX, Color::Yellow, 170);

            if (_showError && !_kb._error.empty())
            {
                posY += 4;
                Renderer::DrawSysStringReturn(reinterpret_cast<const u8 *>(_kb._error.c_str()), posX, posY, maxX, Color::Red, 190);
            }

            int helpY = 172;
            const char *help = _converting ? "X/↑↓:候補を選ぶ  ←→:前/次の文節\nL/R:文節を短く/長く  A:確定\nB:変換をやめる  START:決定"
                                           : "A長押し+←→:範囲選択  X:変換\nL/R:面の切り替え  Y:1文字消す\nB:取消/やめる  START:決定";
            Renderer::DrawSysStringReturn(reinterpret_cast<const u8 *>(help), posX, helpY, maxX, Color::Gray, 220);
            // 変換辞書の状態（見つからない・読めないときは橙）
            int y = 140;
            const std::string &st = _dict.Status();
            bool bad = _dict.Status().find("見つかりません") != std::string::npos || st.find("エラー") != std::string::npos || st.find("空") != std::string::npos;
            Renderer::DrawSysStringReturn(reinterpret_cast<const u8 *>(st.c_str()), posX, y, maxX, bad ? Color::Orange : Color::Gray, 172);
        }

        void _RenderBottom(void)
        {
            const auto &theme = Preferences::Settings.Keyboard;
            Renderer::SetTarget(BOTTOM);
            Renderer::DrawRect(kArea, theme.Background);

            _RenderInput();
            _RenderCandidates();

            for (size_t i = 0; i < _keys.size(); i++)
            {
                const JKey &k = _keys[i];
                bool on = static_cast<int>(i) == _pressedKey || (k.action == A_CAPS && _caps);
                const Color &text = on ? theme.KeyTextPressed : theme.KeyText;
                const Color &back = on ? theme.KeyBackgroundPressed : theme.KeyBackground;
                Renderer::DrawRect(k.rect, back);
                Renderer::DrawRect(k.rect, Color::Gray, false);
                if (k.action == A_FLICK)
                    _RenderFlickKey(k, text, back);
                else
                    DrawCentered(k.label, k.rect, text);
            }
            if (_flicking && _pressedKey >= 0)
                _RenderCross();
        }

        static Color _Dim(const Color &t, const Color &b)
        {
            return Color((t.r * 2 + b.r) / 3, (t.g * 2 + b.g) / 3, (t.b * 2 + b.b) / 3);
        }

        void _RenderFlickKey(const JKey &k, const Color &text, const Color &back)
        {
            const int x = k.rect.leftTop.x, y = k.rect.leftTop.y, w = k.rect.size.x, h = k.rect.size.y;
            const IntRect upper(x, y + 2, w, 16), lower(x, y + h - 18, w, 16);
            char32_t c[5];
            _Letters(k.value, c);
            if (k.value >= kAbcKey)
            {
                DrawCentered(JpIme::Encode(c[2]), upper, _Dim(text, back));
                DrawCentered(JpIme::Encode(c[0]), lower, text);
                return;
            }
            const Flick &f = kFlick[k.value];
            const std::string label = k.value < 10 ? JpIme::Encode(c[0]) : f.label;
            if (f.hint == nullptr)
            {
                DrawCentered(label, k.rect, text);
                return;
            }
            DrawCentered(label, upper, text);
            DrawCentered(f.hint, lower, _Dim(text, back));
        }

        // 押している間、十字に文字を出す
        void _RenderCross(void)
        {
            const JKey &k = _keys[_pressedKey];
            if (k.value == kNumKey)
                return;
            const auto &theme = Preferences::Settings.Keyboard;
            const int size = 26;
            char32_t c[5];
            _Letters(k.value, c);
            int cx = k.rect.leftTop.x + k.rect.size.x / 2, cy = k.rect.leftTop.y + k.rect.size.y / 2;
            // kArea からはみ出さない（はみ出すと閉じたあとに残る）
            const int far = size + size / 2;
            if (c[1]) cx = std::max(cx, kArea.leftTop.x + far);
            if (c[3]) cx = std::min(cx, kArea.leftTop.x + kArea.size.x - far);
            if (c[4]) cy = std::min(cy, kArea.leftTop.y + kArea.size.y - far);
            static const signed char dx[5] = {0, -1, 0, 1, 0}, dy[5] = {0, 0, -1, 0, 1};
            const int cur = c[_flickDir] ? _flickDir : 0;
            for (int i = 0; i < 5; i++)
            {
                if (!c[i])
                    continue;
                std::string s;
                switch (c[i])
                {
                case C_CYCLE:   s = "変"; break;
                case C_DAKU:    s = "゛"; break;
                case C_HANDAKU: s = "゜"; break;
                case C_SMALL:   s = "小"; break;
                case C_LEFT:    s = "←"; break;
                case C_RIGHT:   s = "→"; break;
                case C_SPACE:   s = "空"; break;
                default:        s = JpIme::Encode(c[i]);
                }
                const IntRect r(cx - size / 2 + dx[i] * size, cy - size / 2 + dy[i] * size, size, size);
                Renderer::DrawRect(r, i == cur ? Color(96, 96, 96) : theme.KeyBackground);
                Renderer::DrawRect(r, Color::Gray, false);
                DrawCentered(s, r, i == cur ? Color::White : theme.KeyText);
            }
        }

        void _RenderInput(void)
        {
            const auto &theme = Preferences::Settings.Keyboard;
            IntRect box(kBoxX, kInputY, _inputW, kInputH);
            Renderer::DrawRect(box, Color::Black);
            Renderer::DrawRect(box, Color::Gray, false);
            if (_search != nullptr)
            {
                const IntRect clear(kBoxX + _inputW, kInputY, kClearW, kInputH);
                Renderer::DrawRect(clear, theme.KeyBackground);
                Renderer::DrawRect(clear, Color::Gray, false);
                // ×（9 x 9）
                for (int i = 0; i < 9; i++)
                {
                    Renderer::DrawRect(clear.leftTop.x + 8 + i, clear.leftTop.y + 4 + i, 2, 1, theme.KeyText);
                    Renderer::DrawRect(clear.leftTop.x + 16 - i, clear.leftTop.y + 4 + i, 2, 1, theme.KeyText);
                }
                if (_text.empty())
                {
                    int ty = kInputY + 1;
                    Renderer::DrawSysString("チートを検索", kBoxX + 8, ty, kBoxX + _inputW, Color::Gray);
                }
            }

            const int left = kBoxX + 3, right = kBoxX + _inputW - 3;
            std::vector<int> widths(_text.size());
            for (size_t i = 0; i < _text.size(); i++)
                widths[i] = TextWidth(JpIme::Encode(_text[i]));

            // カーソルが見えるように表示の始まりを動かす
            if (_viewStart > _cursor)
                _viewStart = _cursor;
            while (true)
            {
                int w = 0;
                for (size_t i = _viewStart; i < _cursor; i++)
                    w += widths[i];
                if (left + w <= right - 2 || _viewStart >= _cursor)
                    break;
                _viewStart++;
            }

            // 選んでいる文節
            size_t segS = _convStart, segE = _convStart;
            for (size_t i = 0; _converting && i <= _seg; i++)
            {
                segS = segE;
                segE += _segs[i].Text().size();
            }
            // 下線 = 変換している所、まだ確定していないかな
            const size_t lineS = _converting ? _convStart : _compStart, lineE = _converting ? _convStart + _convLen : _HasComp() ? _compEnd : _compStart;
            size_t selS = _HasSelection() ? _SelStart() : 0, selE = _HasSelection() ? _SelEnd() : 0;
            int x = left, cursorX = left;
            for (size_t i = _viewStart; i < _text.size(); i++)
            {
                if (x + widths[i] > right)
                    break;
                if (i >= selS && i < selE)
                    Renderer::DrawRect(IntRect(x, kInputY + 2, widths[i], kInputH - 4), Color(40, 90, 200));
                if (_converting && i >= segS && i < segE)
                    Renderer::DrawRect(IntRect(x, kInputY + 2, widths[i], kInputH - 4), Color(40, 90, 200));
                int y = kInputY + 1;
                Renderer::DrawSysString(JpIme::Encode(_text[i]).c_str(), x, y, right + 20, theme.Input);
                if (i >= lineS && i < lineE)
                    Renderer::DrawLine(x, kInputY + kInputH - 3, widths[i], Color::White, 1);
                if (i + 1 == _cursor)
                    cursorX = x + widths[i];
                x += widths[i];
            }
            if (_cursor == _viewStart)
                cursorX = left;
            if (_blink.GetElapsedTime() < Seconds(0.5f))
                Renderer::DrawLine(cursorX, kInputY + 2, 1, theme.Cursor, kInputH - 4);
        }

        void _RenderCandidates(void)
        {
            IntRect box(kBoxX, kCandY, kBoxW, kCandH);
            Renderer::DrawRect(box, Color::Black);
            Renderer::DrawRect(box, Color::Gray, false);
            int y = kCandY + (kCandH - 16) / 2;
            if (!_converting && !_HasLive())
            {
                if (!_dict.IsOk())
                    Renderer::DrawSysString("辞書が無い：「3gxを更新」で入れる", kBoxX + 5, y, kBoxX + kBoxW, Color::Orange);
                else
                    Renderer::DrawSysString("X か ここをタッチで変換", kBoxX + 5, y, kBoxX + kBoxW, Color::Gray);
                return;
            }

            // 今の候補が見えるようにする
            const int cur = std::max(0, _CandIndex());
            if (cur < _candScroll)
                _candScroll = cur;
            while (true)
            {
                int pos = kBoxX + 2;
                bool visible = false;
                for (int i = _candScroll; i < static_cast<int>(_Cands().size()); i++)
                {
                    int w = _CandWidth(i);
                    if (pos + w > kBoxX + kBoxW)
                        break;
                    if (i == cur)
                        visible = true;
                    pos += w + 2;
                }
                if (visible || _candScroll >= cur)
                    break;
                _candScroll++;
            }

            int pos = kBoxX + 2;
            for (int i = _candScroll; i < static_cast<int>(_Cands().size()); i++)
            {
                std::string s = JpIme::Encode(_Cands()[i]);
                int w = _CandWidth(i);
                if (pos + w > kBoxX + kBoxW)
                    break;
                IntRect r(pos, kCandY + 3, w, kCandH - 6);
                Renderer::DrawRect(r, i == _CandIndex() ? Color(96, 96, 96) : Color(32, 32, 32));
                int ty = kCandY + (kCandH - 16) / 2;
                Renderer::DrawSysString(s.c_str(), pos + 5, ty, std::min(pos + w + 20, kBoxX + kBoxW - 14), Color::White);
                pos += w + 2;
            }
        }
    };

    int KeyboardImpl::_RunJapanese(void)
    {
        JpKeyboardUi ui(*this);
        return ui.Run();
    }

    SearchEnd RunJpSearch(JpSearch &search, const std::string &text)
    {
        KeyboardImpl kb;
        kb.SetMaxInput(30);
        kb.GetInput() = text;
        kb.DisplayTopScreen = true;
        JpKeyboardUi ui(kb, &search);
        return ui.Run() != 0 ? SearchEnd::Cancel : ui.UsedA() ? SearchEnd::Use : SearchEnd::Show;
    }
}
