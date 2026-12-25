#pragma once

#include <CTRPluginFramework.hpp>

#ifndef PLUGIN_VERSION
#define PLUGIN_VERSION "dev"
#endif

namespace SW {
namespace Updater {
    // 通信先とファイル名は、外付けアップデーター（tools/ext/updater/UpdaterExt.cpp）にある

    // メニューの「3gxを更新」
    void Run(CTRPluginFramework::MenuEntry *entry);

    // 終了時の後片付け（ソケットとバッファ）
    void Shutdown(void);
} // namespace Updater
} // namespace SW
