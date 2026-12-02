@ ARM asm / BossAllyStub.s / CTRPF 3gx / Snack World Update v5 — ボススナックをボスのAIで動かす
@ 出撃生成 0x496A54 の 0x496FB8 `bl 0x4655E4` / 0x496FBC `cmp r0,#0` を  ldr pc,[pc,#-4] ; .word sw_stub_boss_ally  に差し替える。
@ 0x4655E4(param id) = CHARA_PARAM の boss 情報（param+0x34 & 4 と param+0x30>>20 の番号）。0 でなければ
@ seq/battle/boss/hs_<CHARAID>.xq を読み込み（0x5A481C, CHARAID は CHARA_BASE から）、そのキャラはスクリプトで動き、
@ おともの AI（0x4DE06C）は 0x5A47C0 で止まる。ボスのスナックは別の param id なので 0 が返り、おともの AI で動いていた。
@ 元の結果が 0 のときだけ sw_boss_ally_check(param id) を呼ぶ（ON かつ ボスのスナックなら 1）。結果は 0 かどうかしか見られない
@ （[sp+0x134] の参照は 0x49744C と 0x4978C4 → 0x565624、後者は自分で引き直して 0 を扱う）。
    .arm
    .section .text.bossally, "ax", %progbits
    .align 2

    .global sw_stub_boss_ally
sw_stub_boss_ally:                     @ r0 = param id ([r5+8])
    push    {r4, lr}
    mov     r4, r0
    ldr     r12, =0x004655E4
    blx     r12
    cmp     r0, #0
    bne     1f
    mov     r0, r4
    bl      sw_boss_ally_check
1:
    pop     {r4, lr}
    cmp     r0, #0                     @ 0x496FBC の元の命令
    ldr     pc, =0x00496FC0
    .ltorg
