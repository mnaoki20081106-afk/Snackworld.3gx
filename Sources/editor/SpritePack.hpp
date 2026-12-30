// C++ / SpritePack.hpp / CTRPF 3gx / Snack World — SWPK sprite packs on SD (tools/swpk.py)
#pragma once

#include <3ds/types.h>
#include <CTRPluginFramework.hpp>
#include <list>
#include <string>
#include <vector>

namespace sw {

// RGB565 + 8-bit alpha (3 bytes per pixel instead of 4). The editor canvas is RGB565, so an opaque pixel
// ends up exactly the same; R/G/B give the 565 value widened back to 8 bits.
struct Sprite {
    u16 w = 0, h = 0;
    std::vector<u16> rgb;                 // RGB565
    std::vector<u8> a;                    // straight alpha
    u8 R(u32 i) const { const u8 v = (u8)(rgb[i] >> 11); return (u8)((v << 3) | (v >> 2)); }
    u8 G(u32 i) const { const u8 v = (u8)((rgb[i] >> 5) & 0x3F); return (u8)((v << 2) | (v >> 4)); }
    u8 B(u32 i) const { const u8 v = (u8)(rgb[i] & 0x1F); return (u8)((v << 3) | (v >> 2)); }
    u8 A(u32 i) const { return a[i]; }
};

// Index is loaded once; pixel data is read on demand and kept in a small LRU cache.
class SpritePack {
public:
    explicit SpritePack(size_t cacheEntries = 64) : _cap(cacheEntries) {}
    bool Open(const std::string &path);                 // remembers the file; the index is read on first use
    void Close();                                       // frees the index and the cache
    void SetCap(size_t entries) { _cap = entries; }     // 1 画面に出る枚数より多くする（少ないと描くたびに SD から読み直す）
    bool Loaded() const { Ensure(); return _ok; }
    bool Has(const std::string &key) const { Ensure(); return FindKey(key) != nullptr; }
    const Sprite *Get(const std::string &key);          // nullptr if missing / read error
private:
    struct Entry { char key[24]; u16 w, h; u32 off; };   // the file's own record, kept sorted by key (no per-key heap node)
    const Entry *FindKey(const std::string &key) const;
    bool ReadIndex();
    void Ensure() const { if (!_tried) { _tried = true; const_cast<SpritePack *>(this)->ReadIndex(); } }
    std::string _path;
    CTRPluginFramework::File _file;                     // 1 枚ごとに開くと遅いので、Close まで開いたまま
    bool _open = false;
    mutable bool _tried = true;
    std::vector<Entry> _index;
    std::list<std::pair<std::string, Sprite>> _lru;
    size_t _cap;
    bool _ok = false;
};

std::string Hex8(u32 v);

} // namespace sw
