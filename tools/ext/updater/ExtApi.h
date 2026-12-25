// 本体（3gx）と外付けアップデーター（ext/updater.bin）の取り決め。両方がこのファイルを使う
#pragma once
#include <stdint.h>

#define EXT_UPDATER_BASE    0x07500000u   // updater.bin を置く場所（リンク先）
#define EXT_UPDATER_REGION  0x00200000u   // そこに借りる量（コード + データ + ヒープ）
#define EXT_SOC_BASE        0x07700000u   // 通信用バッファ
#define EXT_SOC_SIZE        0x00100000u
#define EXT_API_VERSION     1u
#define EXT_PROGRESS_MAGIC  0x31475250u   // "PRG1": この後ろに progress / cancelKey がある本体（v1.0.138 から）

// 戻り値
#define EXT_RESULT_DONE     0u   // 何もしない
#define EXT_RESULT_HOME     2u   // 本体側で HOME メニューに戻る

typedef struct ExtHostApi {
    uint32_t version;              // EXT_API_VERSION
    const char *pluginVersion;     // 本体のバージョン（dist/latest と比べる）
    uint32_t regionBase, regionSize;
    uint32_t socBase, socSize;
    // 画面
    int  (*message)(const char *title, const char *text, int yesNo);   // yesNo: はい=1
    void (*notify)(const char *text);
    // ファイル（3gx の場所からの相対パス。CTRPF の File / Directory と同じ）
    void *(*fileOpen)(const char *path, int create);   // create=0 読み込み、1 書き込み（作る・空にする）
    int  (*fileRead)(void *f, void *buf, uint32_t n);  // 0 = 成功
    int  (*fileWrite)(void *f, const void *buf, uint32_t n);
    uint64_t (*fileSize)(void *f);
    void (*fileClose)(void *f);
    int  (*fileExists)(const char *path);   // 1 = ある
    int  (*fileRemove)(const char *path);   // 0 = 成功
    int  (*fileRename)(const char *from, const char *to);
    int  (*dirExists)(const char *path);
    int  (*dirCreate)(const char *path);
    // v1.0.138 から。古い本体の api はここまでしか無いので、progressMagic が合う時だけ使う
    uint32_t progressMagic;
    // 進み具合の画面を 1 回描く。permille = 0〜1000、canCancel: 下画面に「B: キャンセル」
    void (*progress)(const char *title, const char *line, uint32_t permille, const char *line2, const char *line3, int canCancel);
    int  (*cancelKey)(void);   // B か ✕ を押していれば 1
} ExtHostApi;
