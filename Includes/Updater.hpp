#pragma once

#include <CTRPluginFramework.hpp>

#ifndef PLUGIN_VERSION
#define PLUGIN_VERSION "dev"
#endif

namespace SW {
namespace Updater {
    // 3gx のファイル名（/luma/plugins/0004000000 1C1800/ に置く）
    constexpr const char *kPluginFile = "Snackworld.3gx";
    // 日本語入力の変換辞書（3gx と同じ場所）
    constexpr const char *kDictFile = "kanji-list.txt";
    // 追加データ（ジャラ / スナックエディターの表と画像）の一覧。Release に置く
    constexpr const char *kDataManifest = "data-manifest.txt";
    constexpr const char *kReleaseBase =
        "https://github.com/mnaoki20081106-afk/Snackworld.3gx/releases/latest/download/";

    // メニューの「3gxを更新」
    void Run(CTRPluginFramework::MenuEntry *entry);

    // 終了時の後片付け（ソケットとバッファ）
    void Shutdown(void);
} // namespace Updater
} // namespace SW
