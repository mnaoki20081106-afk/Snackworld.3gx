// 日本語キーボード（CTRPF の文字入力 = QWERTY レイアウトを置き換える）
//
// 操作
//   タッチ        : キーを押す。入力欄をタッチでカーソル移動、候補をタッチでその候補にする
//   十字キー左右  : カーソル移動。A を押しながらだと範囲選択
//   X             : 変換。選んだ範囲（無ければカーソルの前のかな）を候補1に、押すたびに次の候補へ
//   L / R         : 変換中は前 / 次の候補、それ以外はタブ切り替え
//   十字キー上下  : 変換中は前 / 次の候補、それ以外は先頭 / 末尾へ
//   Y             : 1文字消す（選択中は選択範囲を消す）
//   B             : 変換を取り消す → 選択を外す → 入力をやめる
//   START / 決定  : 決定
#include "CTRPluginFrameworkImpl/Menu/KeyboardImpl.hpp"
#include "CTRPluginFrameworkImpl/Preferences.hpp"
#include "CTRPluginFrameworkImpl/System/ProcessImpl.hpp"
#include "CTRPluginFrameworkImpl/System/SystemImpl.hpp"
#include "CTRPluginFrameworkImpl/Graphics/Window.hpp"
#include "CTRPluginFramework/System/File.hpp"
#include "CTRPluginFramework/System/Touch.hpp"
#include "CTRPluginFramework/Utils/Utils.hpp"

#include "JpIme.hpp"

#include <algorithm>

namespace CTRPluginFramework
{
    using JpIme::U32;

    namespace
    {
        enum Action
        {
            A_TEXT = 0,
            A_BACKSPACE,
            A_DAKUTEN,
            A_HANDAKUTEN,
            A_SMALL,
            A_CONVERT,
            A_CAPS,
            A_TAB,      // value = タブ番号
            A_LEFT,
            A_RIGHT,
            A_SPACE,
            A_ENTER,
        };

        struct JKey
        {
            IntRect     rect;
            std::string label;
            std::string text;
            int         action;
            int         value;
        };

        // 5段 × 12列。"BS" は2列分の削除キー
        const char *const kKana[5][12] = {
            {"わ", "ら", "や", "ま", "は", "な", "た", "さ", "か", "あ", "BS", ""},
            {"を", "り", "ゆ", "み", "ひ", "に", "ち", "し", "き", "い", "゛", "゜"},
            {"ん", "る", "よ", "む", "ふ", "ぬ", "つ", "す", "く", "う", "小", "変"},
            {"ー", "れ", "「", "め", "へ", "ね", "て", "せ", "け", "え", "、", "。"},
            {"～", "ろ", "」", "も", "ほ", "の", "と", "そ", "こ", "お", "！", "？"},
        };
        const char *const kAlnum[5][12] = {
            {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "BS", ""},
            {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "-", "="},
            {"a", "s", "d", "f", "g", "h", "j", "k", "l", ";", "'", "Aa"},
            {"z", "x", "c", "v", "b", "n", "m", ",", ".", "/", "?", "!"},
            {"@", "#", "$", "%", "&", "*", "(", ")", "_", "+", ":", "\""},
        };
        const char *const kSymbol[5][12] = {
            {"！", "？", "＃", "＄", "％", "＆", "＊", "＠", "＋", "＝", "BS", ""},
            {"「", "」", "『", "』", "（", "）", "【", "】", "［", "］", "＜", "＞"},
            {"・", "…", "～", "ー", "―", "／", "＼", "｜", "：", "；", "、", "。"},
            {"←", "→", "↑", "↓", "○", "●", "◎", "△", "▲", "□", "■", "☆"},
            {"★", "♪", "※", "〒", "°", "±", "×", "÷", "￥", "＿", "＾", "空"},
        };
        const char *const kTabNames[4] = {"かな", "カナ", "英数", "記号"};

        // 画面の配置。CTRPF の元のキーボードと同じ (20,20)-(300,220) の中だけに描く
        // （外に描くと、キーボードを閉じたあとメニューの外側に残ってしまう）
        const IntRect kArea(20, 20, 280, 200);
        const int kBoxX = 22,   kBoxW = 276;
        const int kInputY = 22, kInputH = 18;
        const int kCandY = 42,  kCandH = 18;
        const int kGridX = 22,  kGridY = 62, kKeyW = 23, kKeyH = 22;
        const int kBarY = 174,  kBarH = 22;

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
            bool IsOk(void) const { return _ok; }
            const std::string &Status(void) const { return _status; }

        private:
            File        _file;
            unsigned    _size{0};
            bool        _tried{false};
            bool        _ok{false};
            int         _openError{0};
            unsigned    _readErrors{0};
            std::string _status{"変換辞書: まだ開いていません（Xで変換すると開く）"};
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
        explicit JpKeyboardUi(KeyboardImpl &kb) : _kb(kb)
        {
            _text = JpIme::Decode(kb._userInput);
            _cursor = _text.size();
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

    private:
        KeyboardImpl       &_kb;
        U32                 _text;
        size_t              _cursor{0};
        int                 _anchor{-1};     // 選択の起点（-1 = 選択なし）
        bool                _aHeld{false};
        int                 _tab{0};
        bool                _caps{false};
        bool                _done{false};
        bool                _showError{false};
        std::vector<JKey>   _keys;
        int                 _pressedKey{-1};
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
        std::vector<U32>    _cands;
        int                 _candIndex{0};
        int                 _candScroll{0};
        DictReader          _dict;

        // ------------------------------------------------------------------
        // キーの組み立て
        // ------------------------------------------------------------------
        void _BuildKeys(void)
        {
            _keys.clear();
            const char *const (*grid)[12] = _tab == 2 ? kAlnum : (_tab == 3 ? kSymbol : kKana);

            for (int row = 0; row < 5; row++)
            {
                for (int col = 0; col < 12; col++)
                {
                    std::string label = grid[row][col];
                    if (label.empty())
                        continue;
                    JKey k;
                    k.rect = IntRect(kGridX + col * kKeyW, kGridY + row * kKeyH, kKeyW - 1, kKeyH - 1);
                    k.value = 0;
                    k.action = A_TEXT;
                    if (label == "BS")
                    {
                        k.rect.size.x = kKeyW * 2 - 1;
                        k.action = A_BACKSPACE;
                        label = "←消";
                    }
                    else if (label == "゛") k.action = A_DAKUTEN;
                    else if (label == "゜") k.action = A_HANDAKUTEN;
                    else if (label == "小") k.action = A_SMALL;
                    else if (label == "変") k.action = A_CONVERT;
                    else if (label == "Aa") k.action = A_CAPS;
                    else if (label == "全空") k.text = "　";
                    else
                    {
                        if (_tab == 1)
                            label = JpIme::Encode(JpIme::ToKata(JpIme::Decode(label)));
                        if (_tab == 2 && _caps && label.size() == 1 && label[0] >= 'a' && label[0] <= 'z')
                            label[0] = label[0] - 'a' + 'A';
                        k.text = label;
                    }
                    k.label = label;
                    _keys.push_back(k);
                }
            }

            // 下の段: タブ ← → 空白 決定
            int x = kBoxX;
            for (int t = 0; t < 4; t++)
            {
                _keys.push_back({IntRect(x, kBarY, 33, kBarH), kTabNames[t], "", A_TAB, t});
                x += 34;
            }
            _keys.push_back({IntRect(x, kBarY, 25, kBarH), "←", "", A_LEFT, 0}); x += 26;
            _keys.push_back({IntRect(x, kBarY, 25, kBarH), "→", "", A_RIGHT, 0}); x += 26;
            _keys.push_back({IntRect(x, kBarY, 37, kBarH), "空白", "", A_SPACE, 0}); x += 38;
            _keys.push_back({IntRect(x, kBarY, kBoxX + kBoxW - x, kBarH), "決定", "", A_ENTER, 0});
        }

        // ------------------------------------------------------------------
        // 編集
        // ------------------------------------------------------------------
        bool _HasSelection(void) const { return _anchor >= 0 && static_cast<size_t>(_anchor) != _cursor; }
        size_t _SelStart(void) const { return std::min(static_cast<size_t>(_anchor), _cursor); }
        size_t _SelEnd(void) const { return std::max(static_cast<size_t>(_anchor), _cursor); }

        void _Commit(void) { _converting = false; _cands.clear(); }
        void _ClearSelection(void) { if (!_aHeld) _anchor = -1; }

        void _DeleteSelection(void)
        {
            size_t s = _SelStart(), e = _SelEnd();
            _text.erase(s, e - s);
            _cursor = s;
            _anchor = _aHeld ? static_cast<int>(_cursor) : -1;
        }

        void _Insert(const U32 &s)
        {
            _Commit();
            if (_HasSelection())
                _DeleteSelection();
            _anchor = -1;
            if (_kb._max && _text.size() + s.size() > _kb._max)
                return;
            _text.insert(_cursor, s);
            _cursor += s.size();
            _showError = false;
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
            _text.erase(_cursor - 1, 1);
            _cursor--;
            _showError = false;
        }

        // カーソルの前の1文字に濁点・半濁点・小文字を付け外しする
        void _ModifyPrev(char32_t (*fn)(char32_t))
        {
            _Commit();
            _anchor = -1;
            if (_cursor == 0)
                return;
            char32_t r = fn(_text[_cursor - 1]);
            if (r)
                _text[_cursor - 1] = r;
        }

        void _MoveCursor(int delta)
        {
            if (_converting)
                _Commit();
            if (!_aHeld)
                _anchor = -1;
            if (delta < 0 && _cursor > 0) _cursor--;
            else if (delta > 0 && _cursor < _text.size()) _cursor++;
        }

        // ------------------------------------------------------------------
        // 変換
        // ------------------------------------------------------------------
        void _ApplyCandidate(int index)
        {
            if (_cands.empty())
                return;
            int n = static_cast<int>(_cands.size());
            _candIndex = ((index % n) + n) % n;
            const U32 &c = _cands[_candIndex];
            _text.replace(_convStart, _convLen, c);
            _convLen = c.size();
            _cursor = _convStart + _convLen;
            _anchor = -1;
        }

        void _StartConvert(void)
        {
            if (_converting)
            {
                _ApplyCandidate(_candIndex + 1);
                return;
            }
            size_t s, e;
            if (_HasSelection())
            {
                s = _SelStart();
                e = _SelEnd();
            }
            else
            {
                // カーソルの前のかなの並び
                e = _cursor;
                s = e;
                while (s > 0 && JpIme::IsKana(_text[s - 1]))
                    s--;
            }
            if (s >= e)
                return;

            _convReading = _text.substr(s, e - s);
            _dict.Open();
            _cands = JpIme::Candidates(_dict.IsOk() ? &_dict : nullptr, _convReading);
            if (_cands.empty())
                return;
            _convStart = s;
            _convLen = e - s;
            _converting = true;
            _candScroll = 0;
            _ApplyCandidate(0);
        }

        void _CancelConvert(void)
        {
            _text.replace(_convStart, _convLen, _convReading);
            _cursor = _convStart + _convReading.size();
            _Commit();
        }

        // ------------------------------------------------------------------
        // 入力
        // ------------------------------------------------------------------
        void _DoKey(const JKey &k)
        {
            switch (k.action)
            {
            case A_TEXT:       _Insert(JpIme::Decode(k.text)); break;
            case A_BACKSPACE:  _Backspace(); break;
            case A_DAKUTEN:    _ModifyPrev(JpIme::ToggleDakuten); break;
            case A_HANDAKUTEN: _ModifyPrev(JpIme::ToggleHandakuten); break;
            case A_SMALL:      _ModifyPrev(JpIme::ToggleSmall); break;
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

        void _TouchCandidate(int x)
        {
            if (!_converting)
                return;
            int pos = kBoxX + 2;
            for (int i = _candScroll; i < static_cast<int>(_cands.size()); i++)
            {
                int w = TextWidth(JpIme::Encode(_cands[i])) + 10;
                if (x >= pos && x < pos + w)
                {
                    _ApplyCandidate(i);
                    return;
                }
                pos += w + 2;
                if (pos > kBoxX + kBoxW)
                    return;
            }
        }

        // 1 = 続ける、0 = 決定、-1 = やめる
        int _OnEvent(Event &event)
        {
            if (event.type == Event::KeyPressed)
            {
                Key key = event.key.code;
                switch (key)
                {
                case Key::A:
                    _aHeld = true;
                    if (_converting)
                        _Commit();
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
                    if (_converting) _ApplyCandidate(_candIndex - 1);
                    else { _tab = (_tab + 3) % 4; _BuildKeys(); }
                    break;
                case Key::R:
                    if (_converting) _ApplyCandidate(_candIndex + 1);
                    else { _tab = (_tab + 1) % 4; _BuildKeys(); }
                    break;
                case Key::DPadUp:
                    if (_converting) _ApplyCandidate(_candIndex - 1);
                    else { if (!_aHeld) _anchor = -1; _cursor = 0; }
                    break;
                case Key::DPadDown:
                    if (_converting) _ApplyCandidate(_candIndex + 1);
                    else { if (!_aHeld) _anchor = -1; _cursor = _text.size(); }
                    break;
                case Key::DPadLeft:
                case Key::DPadRight:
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
                if (event.key.code == Key::A)
                {
                    _aHeld = false;
                    if (_anchor >= 0 && static_cast<size_t>(_anchor) == _cursor)
                        _anchor = -1;
                }
                if (event.key.code == _repeatKey)
                    _repeatKey = (Key)0;
            }
            else if (event.type == Event::TouchBegan)
            {
                int x = event.touch.x, y = event.touch.y;
                if (y >= kInputY && y < kInputY + kInputH)
                    _TouchInput(x);
                else if (y >= kCandY && y < kCandY + kCandH)
                    _TouchCandidate(x);
                else
                {
                    for (size_t i = 0; i < _keys.size(); i++)
                    {
                        if (_keys[i].rect.Contains(x, y))
                        {
                            _pressedKey = static_cast<int>(i);
                            JKey k = _keys[i]; // _BuildKeys で作り直されることがあるのでコピー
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
            // 十字キー左右の押しっぱなし
            if (_repeatKey != (Key)0)
            {
                Time wait = _repeating ? Milliseconds(70) : Milliseconds(400);
                if (_repeatClock.HasTimePassed(wait))
                {
                    _MoveCursor(_repeatKey == Key::DPadLeft ? -1 : 1);
                    _repeating = true;
                    _repeatClock.Restart();
                    _blink.Restart();
                }
            }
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
            const char *help = "A長押し+←→:範囲選択  X:変換(次の候補)\nL/R:前/次の候補  Y:1文字消す\nB:変換取消/やめる  START:決定";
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
                bool on = static_cast<int>(i) == _pressedKey
                       || (k.action == A_TAB && k.value == _tab)
                       || (k.action == A_CAPS && _caps);
                Renderer::DrawRect(k.rect, on ? theme.KeyBackgroundPressed : theme.KeyBackground);
                Renderer::DrawRect(k.rect, Color::Gray, false);
                DrawCentered(k.label, k.rect, on ? theme.KeyTextPressed : theme.KeyText);
            }

            int y = kBarY + kBarH + 2;
            Renderer::DrawSysString("X:変換 A+←→:選択 START:決定", kBoxX, y, kBoxX + kBoxW, Color::Gray);
        }

        void _RenderInput(void)
        {
            const auto &theme = Preferences::Settings.Keyboard;
            IntRect box(kBoxX, kInputY, kBoxW, kInputH);
            Renderer::DrawRect(box, Color::Black);
            Renderer::DrawRect(box, Color::Gray, false);

            const int left = kBoxX + 3, right = kBoxX + kBoxW - 3;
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

            size_t selS = _HasSelection() ? _SelStart() : 0, selE = _HasSelection() ? _SelEnd() : 0;
            int x = left, cursorX = left;
            for (size_t i = _viewStart; i < _text.size(); i++)
            {
                if (x + widths[i] > right)
                    break;
                if (i >= selS && i < selE)
                    Renderer::DrawRect(IntRect(x, kInputY + 2, widths[i], kInputH - 4), Color(40, 90, 200));
                if (_converting && i >= _convStart && i < _convStart + _convLen)
                {
                    Renderer::DrawRect(IntRect(x, kInputY + 2, widths[i], kInputH - 4), Color(60, 60, 60));
                    Renderer::DrawLine(x, kInputY + kInputH - 3, widths[i], Color::White, 1);
                }
                int y = kInputY + 1;
                Renderer::DrawSysString(JpIme::Encode(_text[i]).c_str(), x, y, right + 20, theme.Input);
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
            Renderer::DrawRect(box, Color(20, 20, 40));
            int y = kCandY + 1;
            if (!_converting)
            {
                Renderer::DrawSysString("Xで変換", kBoxX + 4, y, kBoxX + kBoxW, Color::Gray);
                return;
            }

            // 今の候補が見えるようにする
            if (_candIndex < _candScroll)
                _candScroll = _candIndex;
            while (true)
            {
                int pos = kBoxX + 2;
                bool visible = false;
                for (int i = _candScroll; i < static_cast<int>(_cands.size()); i++)
                {
                    int w = TextWidth(JpIme::Encode(_cands[i])) + 10;
                    if (pos + w > kBoxX + kBoxW)
                        break;
                    if (i == _candIndex)
                        visible = true;
                    pos += w + 2;
                }
                if (visible || _candScroll >= _candIndex)
                    break;
                _candScroll++;
            }

            int pos = kBoxX + 2;
            for (int i = _candScroll; i < static_cast<int>(_cands.size()); i++)
            {
                std::string s = JpIme::Encode(_cands[i]);
                int w = TextWidth(s) + 10;
                if (pos + w > kBoxX + kBoxW)
                    break;
                IntRect r(pos, kCandY + 1, w, kCandH - 2);
                Renderer::DrawRect(r, i == _candIndex ? Color(40, 90, 200) : Color(45, 45, 70));
                int ty = kCandY + 1;
                Renderer::DrawSysString(s.c_str(), pos + 5, ty, pos + w + 20, Color::White);
                pos += w + 2;
            }
        }
    };

    int KeyboardImpl::_RunJapanese(void)
    {
        JpKeyboardUi ui(*this);
        return ui.Run();
    }
}
