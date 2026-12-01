// C++20 / BossScale.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update v5 — ボススナックの大きさ補正
//
// キャラの大きさはスナックの構造体ではなく、キャラごとの表 chara_scale_3.00.12.cfg.bin の CHARA_SCALE_INFO
// （p0 = CHARA_BASE id、p1..p4 = 大きさ 4 つ）で決まる。スナックとして出たときの大きさは 4 列目
// （実機 2026-12-01: v1.0.76 のテストで 4 列目を 1.0 にしたら聖王デミグラスが元の大きさになった）。
//   例: 魔王デミグラス  1 / 1 / 0.35 / 1      聖王デミグラス  1 / 1 / 0.35 / 0.5
// ON の間、RAM のボス 38 体の行で 4 列目が 1.0 より小さいもの（聖王 0.5・ヴァンパイア / 地獄のジョーカー 0.85）を 1.0 にする。
// 1.0 以上の行は触らない。OFF で元に戻す。
// 探す形は 2 通り: cfg.bin そのまま（int の 1 は int のまま）と、読み込み後の float
#include "Cheats.hpp"
#include "Game.hpp"
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace SW {
using namespace CTRPluginFramework;

namespace {

struct ScaleRow { u32 baseId; u32 v[4]; };   // v = cfg.bin の値そのまま（int 1 は 0x00000001）

// tools/editor で data/jara/snack.csv のボス（group ボス）と chara_scale_3.00.12.cfg.bin（DLC romfs）から生成
const ScaleRow kBossRows[] = {
    {0x6846E208, {0x00000001, 0x3FAE147B, 0x3EA3D70B, 0x3FAE147B}},   // メドゥーサ
    {0x6A005C51, {0x00000001, 0x3FB33333, 0x3E4CCCCD, 0x3FB33333}},   // クラーケン
    {0x6E8D20E3, {0x00000001, 0x00000001, 0x3EC28F5C, 0x00000001}},   // セイ
    {0x6BC23666, {0x00000001, 0x00000001, 0x3EC28F5C, 0x00000001}},   // レーン
    {0x6F4F4AD4, {0x00000001, 0x3F8CCCCD, 0x3E6147AE, 0x3F8CCCCD}},   // フェニックス
    {0x5A70808A, {0x00000001, 0x3FAE147B, 0x3EA3D70B, 0x3FAE147B}},   // ゴルゴーン
    {0x6D09F48D, {0x00000001, 0x3FC00000, 0x3E99999A, 0x3FC00000}},   // 凶悪ブタ子
    {0xD7F32DB1, {0x00000001, 0x3F99999A, 0x3E6147AE, 0x3F99999A}},   // デュラハン
    {0x731B6D10, {0x00000001, 0x3FB33333, 0x3E4CCCCD, 0x3FB33333}},   // レイトーイカ
    {0x6CCB9EBA, {0x00000001, 0x3F59999A, 0x3EA3D70B, 0x3F59999A}},   // ヴァンパイア
    {0x5D792856, {0x00000001, 0x3F8CCCCD, 0x3E6147AE, 0x3F8CCCCD}},   // 朱雀
    {0x722006E3, {0x00000001, 0x00000001, 0x3EF5C290, 0x00000001}},   // レドラ
    {0x6B3B37A2, {0x00000001, 0x00000001, 0x3EF5C290, 0x00000001}},   // ブルド
    {0x40166461, {0x00000001, 0x00000001, 0x3EF5C290, 0x00000001}},   // グリゴン
    {0x75D0AFFB, {0x00000001, 0x3F59999A, 0x3EA3D70B, 0x3F59999A}},   // 地獄のジョーカー
    {0xCEE81CF0, {0x00000001, 0x3F99999A, 0x3E6147AE, 0x3F99999A}},   // 天狗王
    {0x72D90727, {0x00000001, 0x00000001, 0x3EC28F5C, 0x00000001}},   // ユウコ
    {0x779611A2, {0x00000001, 0x00000001, 0x3EC28F5C, 0x00000001}},   // アツコ
    {0xD37E5103, {0x00000001, 0x3FB33333, 0x3EBD70A4, 0x3FB33333}},   // ガーディアン
    {0xC24F2A83, {0x00000001, 0x00000002, 0x3ED70A3E, 0x00000002}},   // 真魔獣ビネゲレス
    {0xCA656042, {0x00000001, 0x3FB33333, 0x3EBD70A4, 0x3FB33333}},   // 白銀兵
    {0x6655B3B0, {0x00000001, 0x00000001, 0x3DA3D70A, 0x00000001}},   // 魔王竜スカードン
    {0xE1483381, {0x00000001, 0x3FB33333, 0x3EBD70A4, 0x3FB33333}},   // マジンガーディアン
    {0xF85302C0, {0x00000001, 0x3FB33333, 0x3EBD70A4, 0x3FB33333}},   // ゲッターガーディアン
    {0xDB541BC2, {0x00000001, 0x00000002, 0x3ED70A3E, 0x00000002}},   // 闇魔獣ビネガロス
    {0x6797D987, {0x00000001, 0x3FB33333, 0x3E75C290, 0x00000001}},   // ケルベロス
    {0xD477F9DF, {0x00000001, 0x3FA66666, 0x3EA8F5C3, 0x00000001}},   // ゾンビキング
    {0xC1CBFEED, {0x00000001, 0x00000001, 0x3E6B851F, 0x00000001}},   // 聖竜デアファルコン
    {0xCD6CC89E, {0x00000001, 0x3FA66666, 0x3EA8F5C3, 0x00000001}},   // 死霊王ネクロード
    {0x7E8CE8C6, {0x00000001, 0x3FB33333, 0x3E75C290, 0x00000001}},   // オルトロス
    {0x7F4E82F1, {0x00000001, 0x00000001, 0x3DA3D70A, 0x00000001}},   // 神祖竜スカーギラン
    {0xDEE9D4D5, {0x00000001, 0x3FA00000, 0x3E8A3D71, 0x00000001}},   // ファイアードラゴン
    {0xD8D0CFAC, {0x00000001, 0x00000001, 0x3E6B851F, 0x00000001}},   // 黒竜ダークファルク
    {0xC484E868, {0x00000001, 0x3F4CCCCD, 0x3E428F5C, 0x00000001}},   // ギリメカラ
    {0xC00994DA, {0x00000001, 0x00000001, 0x3EB33334, 0x00000001}},   // 魔王デミグラス
    {0xC7F2E594, {0x00000001, 0x3FA00000, 0x3E8A3D71, 0x00000001}},   // マシンドレイク
    {0xD912A59B, {0x00000001, 0x00000001, 0x3EB33334, 0x3F000000}},   // 聖王デミグラス
    {0xDD9FD929, {0x00000001, 0x3F4CCCCD, 0x3E428F5C, 0x00000001}},   // 象魔神タイラント
};

constexpr u32 kFloatOne = 0x3F800000;
constexpr int kCol = 3;                        // 4 列目 = スナックとして出たときの大きさ
inline u32 AsFloatBits(u32 cfgWord) { return cfgWord == 1 ? kFloatOne : cfgWord; }   // int 1 → 1.0f

struct Hit {
    u32 addr;        // baseId のアドレス
    u32 baseId;
    u32 orig;        // 4 列目の元の値
};

std::vector<Hit> sHits;
bool sApplied = false;
u32  sRetry = 0;       // 見つからないときの再探索までのフレーム
bool sToldMissing = false;

float BitsToFloat(u32 b) { float f; std::memcpy(&f, &b, 4); return f; }

// 4 列目が 1.0 より小さい行だけ集める。読めないページは飛ばす
void Scan() {
    sHits.clear();
    std::unordered_map<u32, const ScaleRow *> ids;
    for (const ScaleRow &r : kBossRows)
        if (r.v[kCol] != 1 && BitsToFloat(r.v[kCol]) < 1.0f) ids.emplace(r.baseId, &r);
    static const u32 kRanges[][2] = {{0x08000000, 0x10000000}, {0x14000000, 0x1C000000}, {0x30000000, 0x38000000}};
    for (const auto &rg : kRanges) {
        for (u32 page = rg[0]; page < rg[1]; page += 0x1000) {
            if (!Process::CheckAddress(page, MEMPERM_READ)) continue;
            const volatile u32 *p = reinterpret_cast<const volatile u32 *>(page);
            for (u32 i = 0; i < 0x400; ++i) {
                const u32 w = p[i];
                auto it = ids.find(w);
                if (it == ids.end()) continue;
                const u32 a = page + i * 4;
                if (a + 20 > rg[1] || (((a + 16) & ~0xFFFu) != page && !Process::CheckAddress(a + 16, MEMPERM_READ))) continue;
                const volatile u32 *q = reinterpret_cast<const volatile u32 *>(a);
                bool raw = true, flt = true;
                for (int k = 0; k < 4; ++k) {
                    raw = raw && q[1 + k] == it->second->v[k];
                    flt = flt && q[1 + k] == AsFloatBits(it->second->v[k]);
                }
                if (raw || flt) sHits.push_back(Hit{a, w, (u32)q[1 + kCol]});
            }
        }
    }
}

// 行がまだそこにあるか（ゲームが表を読み直していたら id が変わる）
bool StillThere(const Hit &h) {
    u32 id = 0;
    return Process::CheckAddress(h.addr + 4 + kCol * 4) && Process::Read32(h.addr, id) && id == h.baseId;
}

void Restore() {
    for (const Hit &h : sHits)
        if (StillThere(h)) Process::Write32(h.addr + 4 + kCol * 4, h.orig);
    sHits.clear();
    sApplied = false;
}

} // namespace

void BossScaleFix(MenuEntry *entry) {
    if (!IsSupportedBuild()) return;
    if (!entry->IsActivated()) {
        if (sApplied) Restore();
        return;
    }
    if (!sApplied) {
        if (sRetry > 0) { --sRetry; return; }
        Scan();
        if (sHits.empty()) {
            if (!sToldMissing) { OSD::Notify("BossScale: rows not found yet, retrying"); sToldMissing = true; }
            sRetry = 300;   // 表がまだ読まれていないかもしれないので、10 秒ほど後にもう一度
            return;
        }
        sApplied = true;
        sToldMissing = false;
    }
    // 毎フレーム: 行が消えていたら探し直し、値が戻されていたら書き直す
    for (const Hit &h : sHits) {
        if (!StillThere(h)) { sHits.clear(); sApplied = false; return; }
        u32 v = 0;
        Process::Read32(h.addr + 4 + kCol * 4, v);
        if (v != kFloatOne) Process::Write32(h.addr + 4 + kCol * 4, kFloatOne);   // 4 列目は元が float なので float の 1.0
    }
}

} // namespace SW
