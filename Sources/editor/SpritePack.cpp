// C++ / SpritePack.cpp / CTRPF 3gx / Snack World
#include "SpritePack.hpp"
#include <CTRPluginFramework.hpp>
#include <cstring>

using CTRPluginFramework::File;

namespace sw {

namespace {
struct Head { char magic[4]; u16 version, r0; u32 count, r1; };
struct Rec  { char key[24]; u16 w, h; u32 off; };
static_assert(sizeof(Head) == 16 && sizeof(Rec) == 32, "SWPK layout");
}

bool SpritePack::Open(const std::string &path)
{
    _ok = false; _index.clear(); _lru.clear(); _path = path;
    File f;
    if (File::Open(f, path, File::READ) != 0) return false;
    Head h{};
    bool good = f.Read(&h, sizeof h) == 0 && std::memcmp(h.magic, "SWPK", 4) == 0 && h.version == 1 && h.count < 8192;
    const u64 size = good ? f.GetSize() : 0;
    std::vector<Rec> recs(good ? h.count : 0);
    if (good && h.count) good = f.Read(recs.data(), (u32)(recs.size() * sizeof(Rec))) == 0;
    f.Close();
    if (!good) return false;
    for (const Rec &r : recs) {
        if (!r.w || !r.h || r.w > 400 || r.h > 240 || r.off + (u64)r.w * r.h * 4 > size) return false;
        char k[25]; std::memcpy(k, r.key, 24); k[24] = 0;
        _index[k] = { r.w, r.h, r.off };
    }
    _ok = true;
    return true;
}

void SpritePack::Close()
{
    _ok = false;
    std::unordered_map<std::string, Entry>().swap(_index);
    _lru.clear();
    std::string().swap(_path);
}

const Sprite *SpritePack::Get(const std::string &key)
{
    if (!_ok) return nullptr;
    for (auto it = _lru.begin(); it != _lru.end(); ++it)
        if (it->first == key) { _lru.splice(_lru.begin(), _lru, it); return &_lru.front().second; }
    auto e = _index.find(key);
    if (e == _index.end()) return nullptr;
    Sprite s; s.w = e->second.w; s.h = e->second.h; s.px.resize((size_t)s.w * s.h);
    File f;
    if (File::Open(f, _path, File::READ) != 0) return nullptr;
    const bool good = f.Seek(e->second.off, File::SET) == 0 && f.Read(s.px.data(), (u32)(s.px.size() * 4)) == 0;
    f.Close();
    if (!good) return nullptr;
    _lru.emplace_front(key, std::move(s));
    if (_lru.size() > _cap) _lru.pop_back();
    return &_lru.front().second;
}

} // namespace sw
