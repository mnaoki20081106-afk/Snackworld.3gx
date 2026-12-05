// 外付けアップデーターの中で、CTRPF の File / Directory / MessageBox / OSD / Utils::Format の代わりをする
// （中身は本体の関数を ExtHostApi で呼ぶ。Updater の処理は本体にあったときのまま使う）
#pragma once
#include <3ds/types.h>
#include <cstdarg>
#include <cstdio>
#include <string>
#include "ExtApi.h"

namespace Shim {
extern const ExtHostApi *gApi;

enum class DialogType { DialogOk, DialogYesNo };

struct MessageBox {
    std::string title, text;
    DialogType type;
    MessageBox(const std::string &t, const std::string &x, DialogType d = DialogType::DialogOk) : title(t), text(x), type(d) {}
    bool operator()() const { return gApi->message(title.c_str(), text.c_str(), type == DialogType::DialogYesNo) != 0; }
};

namespace OSD { inline void Notify(const std::string &s) { gApi->notify(s.c_str()); } }

namespace Utils {
inline std::string Format(const char *fmt, ...) {
    char buf[512];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    return buf;
}
}

class File {
public:
    enum Mode { READ = 0, RWC = 1 };
    enum class OPResult { SUCCESS = 0, FAILED = -1 };
    ~File() { Close(); }
    static OPResult Open(File &f, const std::string &path, Mode m) {
        f.Close();
        f._h = gApi->fileOpen(path.c_str(), m == RWC);
        return f._h ? OPResult::SUCCESS : OPResult::FAILED;
    }
    OPResult Read(void *b, u32 n) { return gApi->fileRead(_h, b, n) == 0 ? OPResult::SUCCESS : OPResult::FAILED; }
    OPResult Write(const void *b, u32 n) { return gApi->fileWrite(_h, b, n) == 0 ? OPResult::SUCCESS : OPResult::FAILED; }
    u64 GetSize() { return gApi->fileSize(_h); }
    void Flush() {}
    void Close() { if (_h) { gApi->fileClose(_h); _h = nullptr; } }
    static int Exists(const std::string &p) { return gApi->fileExists(p.c_str()); }
    static int Remove(const std::string &p) { return gApi->fileRemove(p.c_str()); }
    static OPResult Rename(const std::string &a, const std::string &b) {
        return gApi->fileRename(a.c_str(), b.c_str()) == 0 ? OPResult::SUCCESS : OPResult::FAILED;
    }
private:
    void *_h = nullptr;
};
inline bool operator!=(File::OPResult a, int b) { return (int)a != b; }

namespace Directory {
inline int IsExists(const std::string &p) { return gApi->dirExists(p.c_str()); }
inline int Create(const std::string &p) { return gApi->dirCreate(p.c_str()); }
}
} // namespace Shim
