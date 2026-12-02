@ ARM asm / BossAllyStub.s / CTRPF 3gx / Snack World Update v5 — ボススナックをボスのAIで動かす
@ ボス情報の取得 0x4655E4(param id) を呼んでいる次の 3 か所を  ldr pc,[pc,#-4] ; .word stub  に差し替え、
@ sw_boss_ally_lookup（BossAlly.cpp）を呼ばせる。中で元の 0x4655E4 を呼び、0 でボスのスナックなら、
@ 同じ CHARA_BASE の敵ボスの param からボス情報を返す。
@   0x496FB8 bl / 0x496FBC cmp r0,#0   出撃生成: ボスのスクリプト hs_<CHARAID>.xq を読むか
@   0x4DAC88 bl / 0x4DAC8C movs r1,r0  0x4DAC28 ボスのフェーズ設定（アクター +0x90D / +0x908）
@   0x6E09C8 bl / 0x6E09CC movs r1,r0  0x6E0990 フェーズのスクリプトを毎回動かす
@ 2 つ目の命令はスタブの中でやって、その次へ戻る。r0-r3 / r12 / lr は元の bl でも壊れるので守らない。
    .arm
    .section .text.bossally, "ax", %progbits
    .align 2

    .global sw_stub_boss_spawn
sw_stub_boss_spawn:
    push    {r12, lr}
    bl      sw_boss_ally_lookup
    pop     {r12, lr}
    cmp     r0, #0
    ldr     pc, =0x00496FC0

    .global sw_stub_boss_phase
sw_stub_boss_phase:
    push    {r12, lr}
    bl      sw_boss_ally_lookup
    pop     {r12, lr}
    movs    r1, r0
    ldr     pc, =0x004DAC90

    .global sw_stub_boss_tick
sw_stub_boss_tick:
    push    {r12, lr}
    bl      sw_boss_ally_lookup
    pop     {r12, lr}
    movs    r1, r0
    ldr     pc, =0x006E09D0
    .ltorg
