// 外付けアップデーター（ext/updater.bin）。本体の「3gxを更新」を押した時だけ読み込まれて動く。
// 処理は以前 Sources/Updater.cpp にあったものそのまま。CTRPF の代わりは Shim.hpp（本体の関数を呼ぶ）
#include <3ds.h>
#include <mbedtls/sha256.h>
#include <mbedtls/ssl.h>
#include <mbedtls/version.h>
#include <mbedtls/x509_crt.h>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "curl/curl.h"
#include "RootCAs.hpp"
#include "Plugin.hpp"
#include "Shim.hpp"

namespace Shim {
const ExtHostApi *gApiRaw = nullptr;
unsigned char gHostTls[0x40], gModTls[0x40];
void EnterHost() {
    unsigned char *t = static_cast<unsigned char *>(getThreadLocalStorage());
    std::memcpy(gModTls, t, sizeof gModTls);
    std::memcpy(t, gHostTls, sizeof gHostTls);
}
void LeaveHost() {
    unsigned char *t = static_cast<unsigned char *>(getThreadLocalStorage());
    std::memcpy(t, gModTls, sizeof gModTls);
}
void Log(const char *step) {
    HostGuard g;
    // 最後に通った段階だけを書く（固まったらこのファイルの中身がその場所）
    void *o = gApiRaw->fileOpen("ext/updater_log.txt", 1);
    if (o) { gApiRaw->fileWrite(o, step, (uint32_t)std::strlen(step)); gApiRaw->fileClose(o); }
}
}
using namespace Shim;
using SW::kRootCAs;

static const char *gPluginVersion = "";
static constexpr const char *kPluginFile = PLUGIN_NAME ".3gx";
// 既定のブランチの dist/latest（tools/publish.py が作る。形は GitHub の Release の JSON と同じ）。Mana.3gx と同じ方式
static constexpr const char *kLatestUrl = "https://raw.githubusercontent.com/" PLUGIN_REPO "/HEAD/dist/latest";

// ---------------------------------------------------------------------------
// SHA-256（mbedTLS 2.x / 3.x 両対応）
// ---------------------------------------------------------------------------
class Sha256 {
public:
    Sha256() {
        mbedtls_sha256_init(&_ctx);
#if MBEDTLS_VERSION_NUMBER >= 0x03000000
        mbedtls_sha256_starts(&_ctx, 0);
#else
        mbedtls_sha256_starts_ret(&_ctx, 0);
#endif
    }
    ~Sha256() { mbedtls_sha256_free(&_ctx); }

    void Update(const void *data, size_t size) {
#if MBEDTLS_VERSION_NUMBER >= 0x03000000
        mbedtls_sha256_update(&_ctx, static_cast<const unsigned char *>(data), size);
#else
        mbedtls_sha256_update_ret(&_ctx, static_cast<const unsigned char *>(data), size);
#endif
    }

    std::string HexDigest(void) {
        unsigned char out[32];
#if MBEDTLS_VERSION_NUMBER >= 0x03000000
        mbedtls_sha256_finish(&_ctx, out);
#else
        mbedtls_sha256_finish_ret(&_ctx, out);
#endif
        std::string hex;
        for (unsigned char c : out)
            hex += Utils::Format("%02x", c);
        return hex;
    }

private:
    mbedtls_sha256_context _ctx;
};

// ---------------------------------------------------------------------------
// 進み具合の画面（描くのは本体）。Mana.3gx と同じく、0.1 秒ごとに描き、速さは 0.5 秒ごとに測る。B でキャンセル
// ---------------------------------------------------------------------------
static bool HasProgress() { return gApiRaw->progressMagic == EXT_PROGRESS_MAGIC; }

static void ShowStep(const std::string &line, u32 permille = 0) {
    if (HasProgress()) HOST(progress, "アップデート", line.c_str(), (uint32_t)permille, "", "", 0);
}

static std::string KiB(u32 bytes) {
    return Utils::Format("%lu.%lu KiB", (unsigned long)(bytes / 1024), (unsigned long)(bytes % 1024 * 10 / 1024));
}

class Progress {
public:
    Progress(const std::string &line, u32 total) : _line(line), _total(total) {
        if (!HasProgress()) return;
        _drawn = _measured = svcGetSystemTick();
        Draw(0);
    }
    bool cancelled = false;

    // curl から何度も呼ばれる。0 以外を返すと通信をやめる
    static int Callback(void *self, curl_off_t, curl_off_t now, curl_off_t, curl_off_t) {
        return static_cast<Progress *>(self)->Tick(static_cast<u32>(now));
    }

private:
    static constexpr u64 kSecond = 268111856ULL;
    int Tick(u32 now) {
        if (!HasProgress()) return 0;
        const u64 t = svcGetSystemTick();
        if (t - _keys >= kSecond / 50) {
            _keys = t;
            if (HOST(cancelKey)) { cancelled = true; return 1; }
        }
        if (t - _measured >= kSecond / 2) {
            _speed = now > _last ? static_cast<u32>((now - _last) * kSecond / (t - _measured)) : 0;
            _last = now;
            _measured = t;
        }
        if (t - _drawn >= kSecond / 10 || (now >= _total && !_full)) {
            _full = now >= _total;
            Draw(now);
            _drawn = svcGetSystemTick();
        }
        return 0;
    }
    void Draw(u32 now) {
        if (now > _total) now = _total;
        const u32 rate = _total ? static_cast<u32>(static_cast<u64>(now) * 10000 / _total) : 0;   // 0.01%
        const std::string size = KiB(now) + " / " + KiB(_total) +
                                 Utils::Format(" (%lu.%02lu%%)", (unsigned long)(rate / 100), (unsigned long)(rate % 100));
        const std::string speed = "速度: " + KiB(_speed) + "/秒";
        HOST(progress, "アップデート", _line.c_str(), (uint32_t)(rate / 10), size.c_str(), speed.c_str(), 1);
    }
    std::string _line;
    u32 _total, _last = 0, _speed = 0;
    u64 _drawn = 0, _measured = 0, _keys = 0;
    bool _full = false;
};

// ---------------------------------------------------------------------------
// HTTP（libcurl + mbedTLS）
// 証明書は GitHub 用のルート証明書を埋め込んで検証する
// ---------------------------------------------------------------------------
static mbedtls_x509_crt sRoots;
static bool             sRootsLoaded = false;

static CURLcode SslContextCallback(CURL *, void *sslCtx, void *) {
    if (!sRootsLoaded) {
        mbedtls_x509_crt_init(&sRoots);
        if (mbedtls_x509_crt_parse(&sRoots, reinterpret_cast<const unsigned char *>(kRootCAs),
                                   sizeof(kRootCAs)) < 0)
            return CURLE_SSL_CACERT_BADFILE;
        sRootsLoaded = true;
    }
    mbedtls_ssl_conf_ca_chain(static_cast<mbedtls_ssl_config *>(sslCtx), &sRoots, nullptr);
    return CURLE_OK;
}

struct Sink {
    std::string *text = nullptr; // テキストとして受け取る
    File        *file = nullptr; // ファイルに書く
    Sha256      *hash = nullptr;
    u32          size = 0;
    bool         failed = false;
};

static size_t WriteCallback(char *ptr, size_t size, size_t nmemb, void *userdata) {
    Sink  *sink = static_cast<Sink *>(userdata);
    size_t len = size * nmemb;
    if (sink->text) {
        if (sink->text->size() + len > 0x10000) // dist/latest は数 KB
            return 0;
        sink->text->append(ptr, len);
    }
    if (sink->file && sink->file->Write(ptr, len) != File::OPResult::SUCCESS) {
        sink->failed = true;
        return 0;
    }
    if (sink->hash)
        sink->hash->Update(ptr, len);
    sink->size += len;
    return len;
}

static CURLcode HttpGet(const std::string &url, Sink &sink, bool verify, long &status, Progress *progress = nullptr) {
    CURL *curl = curl_easy_init();
    if (curl == nullptr)
        return CURLE_FAILED_INIT;

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, PLUGIN_NAME ".3gx-updater");
    curl_easy_setopt(curl, CURLOPT_PROXY, "");
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
    if (progress) {
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, &Progress::Callback);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, progress);
    }
    if (verify) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
        curl_easy_setopt(curl, CURLOPT_CAINFO, nullptr);
        curl_easy_setopt(curl, CURLOPT_CAPATH, nullptr);
        curl_easy_setopt(curl, CURLOPT_SSL_CTX_FUNCTION, SslContextCallback);
    } else {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    }

    CURLcode res = curl_easy_perform(curl);
    status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_cleanup(curl);
    return res;
}

// つながらない・時間切れのときは少し待って2回までやり直す
static bool IsRetryable(CURLcode res) {
    return res == CURLE_OPERATION_TIMEDOUT || res == CURLE_COULDNT_CONNECT || res == CURLE_COULDNT_RESOLVE_HOST ||
           res == CURLE_RECV_ERROR || res == CURLE_SEND_ERROR;
}

static bool IsCertError(CURLcode res) {
    return res == CURLE_PEER_FAILED_VERIFICATION || res == CURLE_SSL_CACERT_BADFILE ||
           res == CURLE_SSL_CONNECT_ERROR;
}

// ---------------------------------------------------------------------------
// dist/latest（JSON）: tag_name = 版、body = 更新内容、assets = ファイル
//   { name, path（3gx からの置き場所）, size, digest "sha256:…", browser_download_url }
// ---------------------------------------------------------------------------
struct Asset {
    std::string path, sha256, url;
    u32         size = 0;
};
struct LatestInfo {
    std::string        version, body;
    Asset              plugin;
    std::vector<Asset> data;   // 変換辞書・エディターの表と画像・アップデーター
};

// 必要な分だけの JSON の読み取り。階層は obj / arr で降りる
class Json {
public:
    explicit Json(const std::string &t) : _p(t.c_str()), _end(t.c_str() + t.size()) {}
    bool ok = true;

    bool Take(char c) {
        Space();
        if (_p < _end && *_p == c) { ++_p; return true; }
        return false;
    }
    void Need(char c) { if (!Take(c)) ok = false; }

    std::string String() {
        std::string out;
        Need('"');
        while (ok && _p < _end && *_p != '"') {
            char c = *_p++;
            if (c == '\\' && _p < _end) {
                c = *_p++;
                if (c == 'n') c = '\n';
                else if (c == 't') c = '\t';
                else if (c == 'r') continue;
                else if (c != '"' && c != '\\' && c != '/') ok = false;   // \uXXXX は publish.py が出さない
            }
            out += c;
        }
        Need('"');
        return out;
    }
    u32 Number() {
        Space();
        char *e = nullptr;
        const u32 v = std::strtoul(_p, &e, 10);
        if (e == _p) ok = false;
        _p = e;
        return v;
    }
    void Skip(int depth = 0) {
        Space();
        if (!ok || _p >= _end || depth > 8) { ok = false; return; }
        if (*_p == '"') { String(); return; }
        if (*_p == '{' || *_p == '[') {
            const bool obj = *_p++ == '{';
            const char close = obj ? '}' : ']';
            if (Take(close)) return;
            do {
                if (obj) { String(); Need(':'); }
                Skip(depth + 1);
            } while (ok && Take(','));
            Need(close);
            return;
        }
        const char *b = _p;
        while (_p < _end && (std::isalnum((unsigned char)*_p) || *_p == '-' || *_p == '+' || *_p == '.')) ++_p;
        if (_p == b) ok = false;
    }

private:
    void Space() { while (_p < _end && (*_p == ' ' || *_p == '\n' || *_p == '\r' || *_p == '\t')) ++_p; }
    const char *_p, *_end;
};

static bool ReadAsset(Json &j, Asset &a) {
    std::string digest;
    j.Need('{');
    do {
        const std::string key = j.String();
        j.Need(':');
        if (key == "path") a.path = j.String();
        else if (key == "digest") digest = j.String();
        else if (key == "browser_download_url") a.url = j.String();
        else if (key == "size") a.size = j.Number();
        else j.Skip();
    } while (j.ok && j.Take(','));
    j.Need('}');
    if (digest.compare(0, 7, "sha256:") == 0) a.sha256 = digest.substr(7);
    // 3gx の場所より上や絶対パスには書かない
    return j.ok && a.sha256.size() == 64 && a.size != 0 && !a.path.empty() && a.path[0] != '/' &&
           a.path.find("..") == std::string::npos && a.url.compare(0, 8, "https://") == 0;
}

static bool ParseLatest(const std::string &text, LatestInfo &info) {
    Json j(text);
    j.Need('{');
    do {
        const std::string key = j.String();
        j.Need(':');
        if (key == "tag_name") info.version = j.String();
        else if (key == "body") info.body = j.String();
        else if (key == "assets") {
            j.Need('[');
            do {
                Asset a;
                if (!ReadAsset(j, a)) return false;
                if (a.path == kPluginFile) info.plugin = a;
                else info.data.push_back(a);
            } while (j.ok && j.Take(','));
            j.Need(']');
        } else j.Skip();
    } while (j.ok && j.Take(','));
    j.Need('}');
    return j.ok && !info.version.empty() && info.plugin.size != 0;
}

// v1.2.3 の比べ方: a が新しければ 1、同じ 0、古い -1。版の形でないもの（dev など）は一番古い扱い
static int CompareVersion(const std::string &a, const std::string &b) {
    int x[3] = {-1, 0, 0}, y[3] = {-1, 0, 0};
    if (std::sscanf(a.c_str(), "v%d.%d.%d", &x[0], &x[1], &x[2]) != 3) x[0] = -1;
    if (std::sscanf(b.c_str(), "v%d.%d.%d", &y[0], &y[1], &y[2]) != 3) y[0] = -1;
    for (int i = 0; i < 3; i++)
        if (x[i] != y[i]) return x[i] > y[i] ? 1 : -1;
    return 0;
}

// ---------------------------------------------------------------------------
// 差し替え: .new に保存 → 今のファイルを .bak へ → .new を本名へ → .bak を削除
// 途中で失敗したら .bak を戻すので、3gx がなくなることはない
// ---------------------------------------------------------------------------
static bool ReplacePlugin(const std::string &newFile, std::string &error) {
    const std::string current = kPluginFile;
    const std::string backup = current + ".bak";

    if (File::Exists(backup) == 1)
        File::Remove(backup);

    bool hadCurrent = File::Exists(current) == 1;
    if (hadCurrent && File::Rename(current, backup) != File::OPResult::SUCCESS) {
        error = "今の3gxを退避できませんでした";
        return false;
    }
    if (File::Rename(newFile, current) != File::OPResult::SUCCESS) {
        if (hadCurrent)
            File::Rename(backup, current);
        error = "新しい3gxを配置できませんでした（元に戻しました）";
        return false;
    }
    if (hadCurrent)
        File::Remove(backup);
    return true;
}

// url を tmp にダウンロードして、サイズと SHA-256 を確かめてから dest に置き換える
static constexpr const char *kCancelled = "キャンセルしました";
static bool DownloadVerified(const std::string &line, const std::string &url, const std::string &dest, const std::string &sha256, u32 size,
                             bool verify, std::string &error) {
    const std::string tmp = dest + ".new";
    CURLcode res = CURLE_OK;
    long     status = 0;
    for (int attempt = 0; attempt < 3; attempt++) {
        if (File::Exists(tmp) == 1)
            File::Remove(tmp);
        File file;
        if (File::Open(file, tmp, File::RWC) != File::OPResult::SUCCESS) {
            error = "一時ファイルを作れませんでした";
            return false;
        }
        Sha256 hash;
        Sink   sink;
        sink.file = &file;
        sink.hash = &hash;
        Progress progress(attempt == 0 ? line : Utils::Format("通信が切れました。もう一度つなぎます... (%d / 3)", attempt + 1), size);
        res = HttpGet(url, sink, verify, status, &progress);
        file.Flush();
        file.Close();
        if (res == CURLE_OK && status == 200 && !sink.failed) {
            if (sink.size != size || hash.HexDigest() != sha256) {
                File::Remove(tmp);
                error = Utils::Format("ファイルの検証に失敗しました\nサイズ: %lu / %lu", sink.size, size);
                return false;
            }
            return true;
        }
        File::Remove(tmp);
        if (progress.cancelled) {
            error = kCancelled;
            return false;
        }
        if (!IsRetryable(res))
            break;
        svcSleepThread(1000000000LL);
    }
    error = Utils::Format("ダウンロードに失敗しました\n(curl %d / HTTP %ld)", res, status);
    return false;
}

// path のファイルが size / sha256 と違うか（無ければ違う）
static bool FileDiffers(const std::string &path, u32 size, const std::string &sha256) {
    File file;
    if (File::Open(file, path, File::READ) != File::OPResult::SUCCESS)
        return true;
    if (file.GetSize() != size)
        return true;
    Sha256              hash;
    std::vector<char>   buf(0x4000);
    u64                 left = file.GetSize();
    while (left > 0) {
        u32 n = left > buf.size() ? buf.size() : static_cast<u32>(left);
        if (file.Read(buf.data(), n) != File::OPResult::SUCCESS)
            return true;
        hash.Update(buf.data(), n);
        left -= n;
    }
    return hash.HexDigest() != sha256;
}

static std::vector<Asset> DataNeedingUpdate(const std::vector<Asset> &files) {
    std::vector<Asset> out;
    for (size_t i = 0; i < files.size(); ++i) {
        ShowStep("ファイルを確認中...", static_cast<u32>(i * 1000 / files.size()));
        if (FileDiffers(files[i].path, files[i].size, files[i].sha256))
            out.push_back(files[i]);
    }
    return out;
}

static u32 TotalSize(const std::vector<Asset> &files) {
    u32 n = 0;
    for (const Asset &f : files)
        n += f.size;
    return n;
}

static std::string DownloadLine(const std::string &name, size_t index, size_t count) {
    return "ダウンロード中... " + name + Utils::Format(" (%u / %u)", (unsigned)index, (unsigned)count);
}

// done = 先に終わったファイル（3gx）の数
static bool UpdateData(const std::vector<Asset> &files, bool verify, std::string &error, size_t done = 0) {
    size_t index = done;
    for (const Asset &f : files) {
        size_t slash = f.path.rfind('/');
        if (slash != std::string::npos) {
            std::string dir = f.path.substr(0, slash);
            if (Directory::IsExists(dir) != 1)
                Directory::Create(dir);
        }
        std::string name = slash == std::string::npos ? f.path : f.path.substr(slash + 1);
        if (!HasProgress()) OSD::Notify("Downloading " + name + "..."); // OSD は日本語が化けるので英字
        if (!DownloadVerified(DownloadLine(name, ++index, done + files.size()), f.url, f.path, f.sha256, f.size, verify, error)) {
            error = name + ": " + error;
            return false;
        }
        const std::string tmp = f.path + ".new";
        if (File::Exists(f.path) == 1)
            File::Remove(f.path);
        if (File::Rename(tmp, f.path) != File::OPResult::SUCCESS) {
            error = name + " を配置できませんでした";
            return false;
        }
    }
    return true;
}

static CURLcode FetchLatest(std::string &text, bool verify, long &status) {
    CURLcode res = CURLE_OK;
    ShowStep("GitHub を確認しています...");
    for (int attempt = 0; attempt < 3; attempt++) {
        if (attempt != 0) svcSleepThread(1000000000LL);
        text.clear();
        Sink sink;
        sink.text = &text;
        res = HttpGet(kLatestUrl, sink, verify, status);
        if (!IsRetryable(res)) break;
    }
    return res;
}

static u32 RunImpl() {
    std::string error;

    // 1. dist/latest を取得
    bool        verify = true;
    std::string text;
    long        status = 0;
    Log("4 latest");
    CURLcode res = FetchLatest(text, verify, status);
    Log(Utils::Format("5 latest curl %d http %ld", (int)res, status).c_str());
    if (res != CURLE_OK && IsCertError(res)) {
        if (!MessageBox("アップデート",
                        Utils::Format("証明書の検証に失敗しました (curl %d)。\n"
                                      "本体の日時がずれていると起きます。\n\n"
                                      "検証なしで続けますか？\n（ファイルのSHA-256は確認します）",
                                      (int)res),
                        DialogType::DialogYesNo)())
            return EXT_RESULT_DONE;
        verify = false;
        res = FetchLatest(text, verify, status);
    }
    if (res != CURLE_OK || status != 200) {
        MessageBox("アップデート", Utils::Format("アップデートの確認に失敗しました\n(curl %d / HTTP %ld)", (int)res, status))();
        return EXT_RESULT_DONE;
    }
    LatestInfo info;
    if (!ParseLatest(text, info)) {
        MessageBox("アップデート", "アップデートの情報の形式が不正です")();
        return EXT_RESULT_DONE;
    }

    // 2. 新しい時だけ更新する（反映待ちで古い情報が来ても、古い版には戻さない）
    const int newer = CompareVersion(info.version, gPluginVersion);
    if (newer < 0) {
        MessageBox("アップデート", Utils::Format("最新です。(%s)", gPluginVersion))();
        return EXT_RESULT_DONE;
    }
    const std::vector<Asset> needData = DataNeedingUpdate(info.data);
    if (newer == 0) {
        if (needData.empty()) {
            MessageBox("アップデート", Utils::Format("最新です。(%s)", gPluginVersion))();
            return EXT_RESULT_DONE;
        }
        if (!MessageBox("アップデート",
                        Utils::Format("プラグインは最新です。(%s)\n\n足りないデータ（%u件、約%luKB）をダウンロードしますか？",
                                      gPluginVersion, (unsigned)needData.size(), (unsigned long)(TotalSize(needData) / 1024)),
                        DialogType::DialogYesNo)())
            return EXT_RESULT_DONE;
        MessageBox("アップデート", UpdateData(needData, verify, error) ? std::string("データを取得しました") : error)();
        return EXT_RESULT_DONE;
    }
    std::string ask = "新しいバージョンがあります。\n\n現在: " + std::string(gPluginVersion) + "\n最新: " + info.version + "\n";
    if (!info.body.empty()) ask += "\n" + info.body + "\n";
    if (!MessageBox("アップデート", ask + "\nアップデートしますか？", DialogType::DialogYesNo)())
        return EXT_RESULT_DONE;

    // 3. .new にダウンロードしながら SHA-256 を計算（時間切れなら2回までやり直す）
    if (!HasProgress()) OSD::Notify("Downloading..."); // OSD は日本語が化けるので英字
    const std::string newFile = std::string(kPluginFile) + ".new";
    if (!DownloadVerified(DownloadLine(kPluginFile, 1, 1 + needData.size()), info.plugin.url, kPluginFile, info.plugin.sha256,
                          info.plugin.size, verify, error)) {
        if (error == kCancelled) {
            MessageBox("アップデート", std::string(kCancelled) + "\n今のバージョンのままです")();
            return EXT_RESULT_DONE;
        }
        MessageBox("アップデート失敗", error + "\n差し替えは中止しました")();
        return EXT_RESULT_DONE;
    }

    // 4. 差し替え
    if (!ReplacePlugin(newFile, error)) {
        File::Remove(newFile);
        MessageBox("アップデート失敗", error)();
        return EXT_RESULT_DONE;
    }

    // 5. 変換辞書・エディターのデータ・アップデーター
    std::string note;
    if (!needData.empty())
        note = UpdateData(needData, verify, error, 1)
                   ? Utils::Format("\nデータ（%u件）も更新しました", (unsigned)needData.size())
                   : "\nデータは更新できませんでした: " + error;

    if (MessageBox("アップデート", info.version + " にアップデートしました" + note + "\nHOMEメニューに戻って再起動しますか？",
                   DialogType::DialogYesNo)())
        return EXT_RESULT_HOME;
    return EXT_RESULT_DONE;
}

extern "C" u32 UpdaterMain(const ExtHostApi *api) {
    gApiRaw = api;
    gPluginVersion = api->pluginVersion;
    Log("2 socInit");
    Result rc = socInit(reinterpret_cast<u32 *>(api->socBase), api->socSize);
    if (R_FAILED(rc)) {
        MessageBox("アップデート", Utils::Format("socInit に失敗 (0x%08lX)", rc))();
        return EXT_RESULT_DONE;
    }
    Log("3 run");
    const u32 r = RunImpl();
    Log("9 done");
    if (sRootsLoaded) { mbedtls_x509_crt_free(&sRoots); sRootsLoaded = false; }
    curl_global_cleanup();
    socExit();
    return r;
}
