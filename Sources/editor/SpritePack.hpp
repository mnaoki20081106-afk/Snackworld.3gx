// C++ / SpritePack.hpp / CTRPF 3gx / Snack World — SWPK sprite packs on SD (tools/swpk.py)
#pragma once

#include <3ds/types.h>
#include <list>
#include <string>
#include <unordered_map>
#include <vector>

namespace sw {

struct Sprite {
    u16 w = 0, h = 0;
    std::vector<u32> px;                  // bytes R,G,B,A in memory order (straight alpha)
    u8 R(u32 i) const { return ((const u8 *)&px[i])[0]; }
    u8 G(u32 i) const { return ((const u8 *)&px[i])[1]; }
    u8 B(u32 i) const { return ((const u8 *)&px[i])[2]; }
    u8 A(u32 i) const { return ((const u8 *)&px[i])[3]; }
};

// Index is loaded once; pixel data is read on demand and kept in a small LRU cache.
class SpritePack {
public:
    explicit SpritePack(size_t cacheEntries = 64) : _cap(cacheEntries) {}
    bool Open(const std::string &path);
    void Close();                                       // frees the index and the cache
    bool Loaded() const { return _ok; }
    bool Has(const std::string &key) const { return _index.count(key) != 0; }
    const Sprite *Get(const std::string &key);          // nullptr if missing / read error
private:
    struct Entry { u16 w, h; u32 off; };
    std::string _path;
    std::unordered_map<std::string, Entry> _index;
    std::list<std::pair<std::string, Sprite>> _lru;
    size_t _cap;
    bool _ok = false;
};

std::string Hex8(u32 v);

} // namespace sw
