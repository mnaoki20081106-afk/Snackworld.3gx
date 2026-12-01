// C++ / Includes/NoteCheck.hpp / CTRPF 3gx (libctrpf 0.7.4) / Snack World
#pragma once

#include <CTRPluginFramework.hpp>

namespace SW {
namespace NoteCheck {

// 診断: メニューを開く直前（PluginMenu::OnOpening）に、全エントリの説明文を CTRPF 0.7.4 の
// TextBox::_GetTextInfos と同じ手順で、実機の文字幅（Font::GetGlyph）を使って折り返してみる。
//  - 同じ位置を 2 回続けて改行位置にする（= CTRPF ならメモリを使い切るまで push_back する）説明文を見つけたら、
//    文字ごとの幅・フォント本来の幅・説明文のバイト列を note_check.txt に書き、その説明文を ASCII の短い文に差し替える
//  - 最初に開いたときは、ループがなくても「個 数 額 値」と、ループの見つかった文字の幅を記録する
void Install(CTRPluginFramework::PluginMenu &menu);

} // namespace NoteCheck
} // namespace SW
