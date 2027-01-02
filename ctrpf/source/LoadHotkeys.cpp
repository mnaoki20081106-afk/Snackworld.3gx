// 保存したホットキーを読む。元は、ホットキーの数が変わった項目（版が上がって増えた・減った）に当たると、そこで読むのをやめるので、
// それより後の項目の分が全部消えてしまう。合わない項目だけ飛ばす
// 元の関数は Makefile が「弱い」印に変えるので、ここにある物が使われる
#include "CTRPluginFrameworkImpl/Menu/PluginMenuImpl.hpp"
#include "CTRPluginFrameworkImpl/Menu/MenuEntryImpl.hpp"
#include "CTRPluginFrameworkImpl/Menu/MenuFolderImpl.hpp"

namespace CTRPluginFramework
{
    void PluginMenuImpl::LoadHotkeysFromFile(const Preferences::Header &header, File &settings)
    {
        if (_runningInstance == nullptr || header.hotkeysCount == 0) return;
        settings.Seek(header.hotkeysOffset, File::SET);
        MenuFolderImpl *const root = _runningInstance->GetRoot();
        for (u32 i = 0; i < header.hotkeysCount; ++i)
        {
            struct { u32 uid, count; } info;
            u32 keys[32];
            if (settings.Read(&info, sizeof info) != 0 || info.count > 32 || settings.Read(keys, info.count * 4) != 0) return;
            MenuItem *const item = root->GetItem(info.uid);
            if (item == nullptr || !item->IsEntry()) continue;
            MenuEntry *const entry = reinterpret_cast<MenuEntryImpl *>(item)->AsMenuEntry();
            if (entry == nullptr || entry->Hotkeys.Count() != info.count) continue;
            for (u32 k = 0; k < info.count; ++k)
            {
                entry->Hotkeys[k] = keys[k];
                if (entry->Hotkeys._callback != nullptr) entry->Hotkeys._callback(entry, k);
            }
            entry->RefreshNote();
        }
    }
}
