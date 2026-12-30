// C++ / SpritePack.cpp / CTRPF 3gx / Snack World
#include "SpritePack.hpp"
#include "HeapRoom.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>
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
    Close();
    _path = path;
    _tried = false;
    return true;
}

bool SpritePack::ReadIndex()
{
    File f;
    if (File::Open(f, _path, File::READ) != 0) return false;
    Head h{};
    bool good = f.Read(&h, sizeof h) == 0 && std::memcmp(h.magic, "SWPK", 4) == 0 && h.version == 1 && h.count < 8192;
    const u64 size = good ? f.GetSize() : 0;
    static_assert(sizeof(Entry) == sizeof(Rec), "Entry is the file record");
    if (good && !HeapRoom((size_t)h.count * sizeof(Entry) * 2)) good = false;   // index + stable_sort buffer
    if (good) _index.resize(h.count);
    if (good && h.count) good = f.Read(_index.data(), (u32)(_index.size() * sizeof(Entry))) == 0;
    f.Close();
    for (const Entry &r : _index)
        if (good && (!r.w || !r.h || r.w > 400 || r.h > 240 || r.off + (u64)r.w * r.h * 4 > size)) good = false;
    if (!good) { std::vector<Entry>().swap(_index); return false; }
    // sorted by key for binary search; same key twice: the later record wins (as the map assignment did)
    std::stable_sort(_index.begin(), _index.end(), [](const Entry &a, const Entry &b) { return std::strncmp(a.key, b.key, 24) < 0; });
    size_t j = 0;
    for (size_t i = 0; i < _index.size(); ++i) {
        if (j && std::strncmp(_index[j - 1].key, _index[i].key, 24) == 0) _index[j - 1] = _index[i];
        else _index[j++] = _index[i];
    }
    _index.resize(j);
    _index.shrink_to_fit();
    _ok = true;
    return true;
}

void SpritePack::Close()
{
    if (_open) { _file.Close(); _open = false; }
    _ok = false;
    _tried = true;
    std::vector<Entry>().swap(_index);
    _lru.clear();
    std::string().swap(_path);
}

const SpritePack::Entry *SpritePack::FindKey(const std::string &key) const
{
    if (key.size() > 24) return nullptr;
    char k[24] = {};
    std::memcpy(k, key.data(), key.size());
    auto it = std::lower_bound(_index.begin(), _index.end(), k, [](const Entry &a, const char *b) { return std::strncmp(a.key, b, 24) < 0; });
    return (it != _index.end() && std::strncmp(it->key, k, 24) == 0) ? &*it : nullptr;
}

const Sprite *SpritePack::Get(const std::string &key)
{
    Ensure();
    if (!_ok) return nullptr;
    for (auto it = _lru.begin(); it != _lru.end(); ++it)
        if (it->first == key) { _lru.splice(_lru.begin(), _lru, it); return &_lru.front().second; }
    const Entry *e = FindKey(key);
    if (!e) return nullptr;
    const size_t n = (size_t)e->w * e->h;
    // one read of the whole picture (RGBA), then 565 + alpha. Room for both while converting.
    // no room: draw without this picture (the cache is not cleared here: a picture fetched earlier in this frame
    // may still be in use)
    // 空きが無い時は、最近使っていない絵から捨てる（この画面で今使っている数枚は残す）
    while (!HeapRoom(n * 7 + 256)) {
        if (_lru.size() <= 8) return nullptr;
        _lru.pop_back();
    }
    std::vector<u32> raw(n);
    if (!_open && !(_open = File::Open(_file, _path, File::READ) == 0)) return nullptr;
    if (_file.Seek(e->off, File::SET) != 0 || _file.Read(raw.data(), (u32)(n * 4)) != 0) {
        _file.Close();                     // 次は開き直す
        _open = false;
        return nullptr;
    }
    Sprite s; s.w = e->w; s.h = e->h;
    s.rgb.resize(n); s.a.resize(n);
    for (size_t i = 0; i < n; ++i) {
        const u8 *p = reinterpret_cast<const u8 *>(&raw[i]);
        s.rgb[i] = (u16)(((p[0] & 0xF8) << 8) | ((p[1] & 0xFC) << 3) | (p[2] >> 3));
        s.a[i] = p[3];
    }
    std::vector<u32>().swap(raw);
    _lru.emplace_front(key, std::move(s));
    if (_lru.size() > _cap) _lru.pop_back();
    return &_lru.front().second;
}

} // namespace sw
