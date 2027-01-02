// 3gx の後ろに付けたファイル（tools/pack.py）。3DS は 3gx のこの部分をメモリに読まないので、使う時だけ自分で読む
#pragma once
#include <CTRPluginFramework.hpp>

namespace SW::Pack {
// name の中身の場所を探し、f を開いてその先頭に合わせる。無ければ false（f は閉じている）
bool Open(const char *name, CTRPluginFramework::File &f, u32 &at, u32 &size);
}
