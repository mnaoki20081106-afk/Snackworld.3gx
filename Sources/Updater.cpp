#include "Updater.hpp"

#include <3ds.h>
#include <malloc.h>
#include <mbedtls/sha256.h>
#include <mbedtls/ssl.h>
#include <mbedtls/version.h>
#include <mbedtls/x509_crt.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "RootCAs.hpp"
#include "csvc.h"
#include "curl/curl.h"

namespace SW {
namespace Updater {
using namespace CTRPluginFramework;

// ---------------------------------------------------------------------------
// ネットワークの準備
// プラグインのヒープは小さいので、ideaCTRPF と同じく 0x7500000 に 1MB 確保して socInit に渡す
// ---------------------------------------------------------------------------
static constexpr u32 kSocBufferAddr = 0x07500000;
static constexpr u32 kSocBufferSize = 0x00100000;
static u32 *sSocBuffer = nullptr;
static bool sSocReady = false;

static bool InitNetwork(std::string &error) {
    if (sSocReady)
        return true;

    Result ret = 0;
    if (System::IsCitra()) {
        sSocBuffer = static_cast<u32 *>(memalign(0x1000, kSocBufferSize));
        if (sSocBuffer == nullptr)
            ret = -1;
    } else {
        ret = svcControlMemoryUnsafe(reinterpret_cast<u32 *>(&sSocBuffer), kSocBufferAddr, kSocBufferSize,
                                     static_cast<MemOp>(MEMOP_REGION_SYSTEM | MEMOP_ALLOC),
                                     static_cast<MemPerm>(MEMPERM_READ | MEMPERM_WRITE));
    }
    if (R_FAILED(ret) || sSocBuffer == nullptr) {
        error = Utils::Format("通信用メモリの確保に失敗 (0x%08lX)", ret);
        return false;
    }

    ret = socInit(sSocBuffer, kSocBufferSize);
    if (R_FAILED(ret)) {
        error = Utils::Format("socInit に失敗 (0x%08lX)", ret);
        Shutdown();
        return false;
    }
    sSocReady = true;
    return true;
}

void Shutdown(void) {
    if (sSocReady) {
        socExit();
        sSocReady = false;
    }
    if (sSocBuffer) {
        if (System::IsCitra())
            free(sSocBuffer);
        else
            svcControlMemoryUnsafe(nullptr, kSocBufferAddr, kSocBufferSize, MEMOP_FREE, static_cast<MemPerm>(0));
        sSocBuffer = nullptr;
    }
}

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
        if (sink->text->size() + len > 4096) // latest.txt はごく小さい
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

static CURLcode HttpGet(const std::string &url, Sink &sink, bool verify, long &status) {
    CURL *curl = curl_easy_init();
    if (curl == nullptr)
        return CURLE_FAILED_INIT;

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "Snackworld.3gx-updater");
    curl_easy_setopt(curl, CURLOPT_PROXY, "");
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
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
// latest.txt: 1行目=バージョン、2行目=SHA-256、3行目=サイズ
//             4行目=kanji-list.txt の SHA-256、5行目=そのサイズ（無ければ辞書は扱わない）
// ---------------------------------------------------------------------------
struct LatestInfo {
    std::string version;
    std::string sha256;
    u32         size = 0;
    std::string dictSha256;
    u32         dictSize = 0;
};

static void ToLowerHex(std::string &s) {
    for (char &c : s)
        if (c >= 'A' && c <= 'F')
            c = c - 'A' + 'a';
}

static std::string Trim(const std::string &s) {
    size_t b = s.find_first_not_of(" \t\r\n");
    size_t e = s.find_last_not_of(" \t\r\n");
    return b == std::string::npos ? "" : s.substr(b, e - b + 1);
}

static bool ParseLatest(const std::string &text, LatestInfo &info) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        size_t nl = text.find('\n', start);
        lines.push_back(Trim(text.substr(start, nl == std::string::npos ? std::string::npos : nl - start)));
        if (nl == std::string::npos)
            break;
        start = nl + 1;
    }
    if (lines.size() < 3 || lines[0].empty() || lines[1].size() != 64)
        return false;
    info.version = lines[0];
    info.sha256 = lines[1];
    ToLowerHex(info.sha256);
    info.size = static_cast<u32>(std::strtoul(lines[2].c_str(), nullptr, 10));
    if (lines.size() >= 5 && lines[3].size() == 64) {
        info.dictSha256 = lines[3];
        ToLowerHex(info.dictSha256);
        info.dictSize = static_cast<u32>(std::strtoul(lines[4].c_str(), nullptr, 10));
    }
    return info.size > 0;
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
static bool DownloadVerified(const std::string &url, const std::string &dest, const std::string &sha256, u32 size,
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
        res = HttpGet(url, sink, verify, status);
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
        if (!IsRetryable(res))
            break;
        svcSleepThread(1000000000LL);
    }
    error = Utils::Format("ダウンロードに失敗しました\n(curl %d / HTTP %ld)", res, status);
    return false;
}

// 変換辞書（kanji-list.txt）が latest.txt の内容と違うか
static bool DictNeedsUpdate(const LatestInfo &info) {
    if (info.dictSize == 0)
        return false;
    File file;
    if (File::Open(file, kDictFile, File::READ) != File::OPResult::SUCCESS)
        return true;
    if (file.GetSize() != info.dictSize)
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
    return hash.HexDigest() != info.dictSha256;
}

static bool UpdateDict(const LatestInfo &info, bool verify, std::string &error) {
    OSD::Notify("Downloading kanji-list.txt..."); // OSD は日本語が化けるので英字
    if (!DownloadVerified(std::string(kReleaseBase) + kDictFile, kDictFile, info.dictSha256, info.dictSize, verify, error))
        return false;
    const std::string tmp = std::string(kDictFile) + ".new";
    if (File::Exists(kDictFile) == 1)
        File::Remove(kDictFile);
    if (File::Rename(tmp, kDictFile) != File::OPResult::SUCCESS) {
        error = "kanji-list.txt を配置できませんでした";
        return false;
    }
    return true;
}

void Run(MenuEntry *entry) {
    std::string error;
    if (!InitNetwork(error)) {
        MessageBox("アップデート", error)();
        return;
    }

    // 1. latest.txt を取得
    bool        verify = true;
    std::string text;
    long        status = 0;
    Sink        sink;
    sink.text = &text;
    CURLcode res = HttpGet(std::string(kReleaseBase) + "latest.txt", sink, verify, status);
    for (int retry = 0; retry < 2 && IsRetryable(res); retry++) {
        svcSleepThread(1000000000LL);
        text.clear();
        sink = Sink();
        sink.text = &text;
        res = HttpGet(std::string(kReleaseBase) + "latest.txt", sink, verify, status);
    }

    if (res != CURLE_OK && IsCertError(res)) {
        if (!MessageBox("アップデート",
                        Utils::Format("証明書の検証に失敗しました (curl %d)。\n"
                                      "本体の日時がずれていると起きます。\n\n"
                                      "検証なしで続けますか？\n（ファイルのSHA-256は確認します）",
                                      res),
                        DialogType::DialogYesNo)())
            return;
        verify = false;
        text.clear();
        sink = Sink();
        sink.text = &text;
        res = HttpGet(std::string(kReleaseBase) + "latest.txt", sink, verify, status);
    }
    if (res != CURLE_OK || status != 200) {
        MessageBox("アップデート", Utils::Format("latest.txt を取得できませんでした\n(curl %d / HTTP %ld)", res, status))();
        return;
    }

    LatestInfo info;
    if (!ParseLatest(text, info)) {
        MessageBox("アップデート", "latest.txt の形式が不正です")();
        return;
    }

    // 2. バージョン確認（3gx が最新でも、変換辞書が無い・古いときは辞書だけ取る）
    bool needDict = DictNeedsUpdate(info);
    if (info.version == PLUGIN_VERSION) {
        if (!needDict) {
            MessageBox("アップデート", Utils::Format("最新版です (%s)", PLUGIN_VERSION))();
            return;
        }
        if (!MessageBox("アップデート", "3gxは最新版です。\n日本語入力の変換辞書（kanji-list.txt）を取得しますか？\n（約2MB）",
                        DialogType::DialogYesNo)())
            return;
        if (!UpdateDict(info, verify, error)) {
            MessageBox("アップデート", error)();
            return;
        }
        MessageBox("アップデート", "kanji-list.txt を取得しました")();
        return;
    }
    if (!MessageBox("アップデート",
                    Utils::Format("新しいバージョンがあります\n\n今: %s\n最新: %s\n\n更新しますか？",
                                  PLUGIN_VERSION, info.version.c_str()),
                    DialogType::DialogYesNo)())
        return;

    // 3. .new にダウンロードしながら SHA-256 を計算（時間切れなら2回までやり直す）
    OSD::Notify("Downloading..."); // OSD は日本語が化けるので英字
    const std::string newFile = std::string(kPluginFile) + ".new";
    if (!DownloadVerified(std::string(kReleaseBase) + kPluginFile, kPluginFile, info.sha256, info.size, verify, error)) {
        MessageBox("アップデート", error + "\n差し替えは中止しました")();
        return;
    }

    // 4. 差し替え
    if (!ReplacePlugin(newFile, error)) {
        File::Remove(newFile);
        MessageBox("アップデート", error)();
        return;
    }

    // 5. 変換辞書
    std::string dictNote;
    if (needDict) {
        if (UpdateDict(info, verify, error))
            dictNote = "\n変換辞書（kanji-list.txt）も更新しました";
        else
            dictNote = "\n変換辞書は更新できませんでした: " + error;
    }

    if (MessageBox("アップデート",
                   Utils::Format("%s に更新しました%s\nHOMEメニューに戻って再起動しますか？", info.version.c_str(), dictNote.c_str()),
                   DialogType::DialogYesNo)())
        Process::ReturnToHomeMenu();
}
} // namespace Updater
} // namespace SW
