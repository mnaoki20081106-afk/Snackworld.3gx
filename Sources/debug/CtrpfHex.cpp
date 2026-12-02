// C++20 / CtrpfHex.cpp / CTRPF 3gx / Snack World — CTRPF に入っている Hex Editor を、メニューの外から開く
//
// CTRPF の Hex Editor はメニュー（PluginMenuImpl::_hexEditor）が持っていて、Search の「Jump in editor」は
// _hexEditor(eventList) → Renderer::EndFrame() を回して使っている（PluginMenuSearch.cpp）。同じことをする。
// _hexEditor は private なので、この 1 ファイルだけ private を public にしてヘッダを読む（並びは変わらない）。
// 新しい HexEditor を作らないのは、コンストラクタがグローバルの __g_hexEditor を書き換えるため。
// 入力は CTRPF の EventManager（hidScanInput）で読むので、CTRPF のプラグインスレッドから呼ぶこと。
#include <3ds.h>
#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
#define private public
#include "CTRPluginFrameworkImpl/Menu/PluginMenuImpl.hpp"
#undef private
#include "CTRPluginFrameworkImpl/System/EventManager.hpp"
#include "CTRPluginFrameworkImpl/Graphics/Renderer.hpp"

namespace dbg {
using namespace CTRPluginFramework;

bool RunCtrpfHexEditor(u32 address) {
    PluginMenuImpl *menu = PluginMenuImpl::GetRunningInstance();
    if (!menu) return false;
    HexEditor &ed = menu->_hexEditor;
    ed.Refresh();
    ed.Goto(address, true);
    EventManager manager(EventManager::EventGroups::GROUP_KEYS | EventManager::EventGroups::GROUP_TOUCH);
    std::vector<Event> events;
    Event event;
    for (;;) {
        events.clear();
        while (manager.PollEvent(event)) events.push_back(event);
        if (ed(events)) break;
        Renderer::EndFrame();
    }
    return true;
}

} // namespace dbg
