// 3gx の後ろに付けたファイル
#include "Pack.hpp"
#include "plgldr.h"
#include <cstring>

namespace SW::Pack {
using namespace CTRPluginFramework;
namespace {
struct Item { char name[8]; u32 at, size; };
struct Foot { char magic[4]; char build[24]; u32 count; };     // ファイルの一番後ろ。その前に Item が count 個

bool Look(const std::string &path, const char *name, File &f, u32 &at, u32 &size) {
    if (File::Open(f, path, File::READ) != File::OPResult::SUCCESS) return false;
    const u32 all = static_cast<u32>(f.GetSize());
    Foot t{};
    Item x[8];
    const auto read = [&](u32 from, void *to, u32 n) { return f.Seek(from, File::SET) == File::OPResult::SUCCESS && f.Read(to, n) == File::OPResult::SUCCESS; };
    if (all > sizeof t && read(all - sizeof t, &t, sizeof t) && !std::memcmp(t.magic, "SWPK", 4) && t.count <= 8 && !std::strncmp(t.build, PLUGIN_VERSION, sizeof t.build - 1) &&
        all > sizeof t + t.count * sizeof(Item) && read(all - sizeof t - t.count * sizeof(Item), x, t.count * sizeof(Item)))
        for (u32 i = 0; i < t.count; ++i)
            if (!std::strncmp(x[i].name, name, 8) && x[i].at < all && x[i].size <= all - x[i].at) {
                at = x[i].at;
                size = x[i].size;
                if (f.Seek(at, File::SET) == File::OPResult::SUCCESS) return true;
            }
    f.Close();
    return false;
}
}

bool Open(const char *name, File &f, u32 &at, u32 &size) {
    static std::string own;                        // 見つけた 3gx
    if (!own.empty() && Look(own, name, f, at, size)) return true;
    char path[256]{};
    if (R_SUCCEEDED(plgLdrInit())) {
        const bool ok = R_SUCCEEDED(PLGLDR__GetPluginPath(path));
        path[255] = 0;
        if (ok && path[0] && Look(path, name, f, at, size)) { own = path; return true; }
    }
    std::vector<std::string> files;                // 場所が分からない時は、同じフォルダの 3gx から探す
    Directory d;
    if (Directory::Open(d, "") == Directory::OPResult::SUCCESS) d.ListFiles(files, ".3gx");
    for (const std::string &p : files) if (Look(p, name, f, at, size)) { own = p; return true; }
    return false;
}
}
