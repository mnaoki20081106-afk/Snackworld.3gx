#pragma once

#include <CTRPluginFramework.hpp>

// スナックワールド (JP) TitleID 0004000000 1C1800 / 更新データ remaster 5 用のアドレス
namespace SW {
namespace Addr {
    // ビルド判定
    constexpr u32 BuildCheck      = 0x003003F4;
    constexpr u32 BuildCheckValue = 0x0BF803F5;

    // グローバル
    constexpr u32 AppPtr       = 0x00804C7C; // アプリ本体
    constexpr u32 BattlePtr    = 0x00804CA8; // [[ここ]] = バトル管理
    constexpr u32 BattleStatus = 0x008B3770; // バトル用ステータスのオブジェクト

    // ゲーム関数
    constexpr u32 FnGetChara = 0x0058BDA8;   // (管理+0x35050, 記録+8) -> キャラ

    // スクラッチ (bss の末尾のページの余白)
    constexpr u32 FlagInvincible = 0x008B8F00;
    constexpr u32 FlagOneHit     = 0x008B8F01;
    constexpr u32 FlagDrain      = 0x008B8F02;
    constexpr u32 FlagNoDeath    = 0x008B8F03;
    constexpr u32 AttackRate     = 0x008B8F04; // 1/16 単位、0 = 無効
    constexpr u32 FlagCritical   = 0x008B8F08;
    constexpr u32 FlagNoRecoil   = 0x008B8F0A;
    constexpr u32 FlagInstant    = 0x008B8F0B;
    constexpr u32 InstantMotionSpeed = 0x008B8F10; // float: 即技発動の倍率 N（攻撃を ÷N で戻すのに使う）
    constexpr u32 InstantCleanupDelay = 0x008B8F34; // u32: 技の終了から片付けまでのフレーム数（表は 0x8B8F38〜0x8B8F7B）
    constexpr u32 InstantKeptLog     = 0x008B8FDC; // u32: exit.s が片付けを後回しにした回数

    // 座標移動＆ムーンジャンプ（tools/move.s と受け渡し）
    constexpr u32 MoveHold = 0x008B8D00; // u32: カメラを止める残りフレーム
    constexpr u32 MoveSnap = 0x008B8D04; // u32: 地面への吸着を切っているキャラ
    constexpr u32 MoveUp   = 0x008B8D08; // u32: 上昇（押している間 2 を書く。move.s が減らす）
    constexpr u32 MoveDown = 0x008B8D0C; // u32: 下降（同上）
    constexpr u32 MoveStep = 0x008B8D10; // float: 水平の移動量
    constexpr u32 MoveRise = 0x008B8D14; // float: 上下の移動量
    constexpr u32 MoveLock = 0x008B8D18; // u32: 2 = カメラ固定、0 = 自由
    constexpr u32 MoveMask = 0x008B8D1C; // u32: 修飾キー（ゲームのパッドのビット）
    constexpr u32 MoveMoved = 0x008B8D20; // u32: 動かしたフレームの印（move.s が 2 を書き、Sources/Map.s が減らす）
    constexpr u32 SlashLoaded = 0x008B8D40; // u32: 斬撃のエフェクトを読み込んだキャラ（ビット。slash.s）
    constexpr u32 SlashWait   = 0x008B8D44; // u32: 読み込みを待っているフレーム
    constexpr u32 ShrineState    = 0x008B8400; // 伏魔御廚子（Shrine.s の ST）
    constexpr u32 ShrineStateEnd = 0x008B85AC;

    // プレイヤー（固定ヒープ）
    constexpr u32 PosX      = 0x0BF8D644;
    constexpr u32 PosY      = 0x0BF8D648;
    constexpr u32 PosZ      = 0x0BF8D64C;
    constexpr u32 FallState = 0x0BF75AA8;
    constexpr u32 FallSlow  = 0x0BF43401;

    // セーブデータ側（固定ヒープ）
    constexpr u32 Money     = 0x0BE82AB8;
    constexpr u32 Items     = 0x0BE84858; // 0x4D 件 × 0x10
    constexpr u32 Materials = 0x0BE850B8; // 0xDF 件 × 0x10
    constexpr u32 Snacks    = 0x0C37A500; // 0x12B 件 × 0x60
}

// 対応ビルドか
bool IsSupportedBuild(void);

// バトル管理 ([[0x804CA8]])。なければ 0
u32 GetBattleManager(void);

// ローカルプレイヤーのエンティティ記録 (0x4CA258 と同じ計算)。なければ 0
u32 GetPlayerRecord(void);

// ローカルプレイヤーのキャラ構造体 (0x58BDA8)。なければ 0
u32 GetPlayerChara(void);

// アプリ本体 (*0x804C7C)。なければ 0
u32 GetApp(void);
} // namespace SW
