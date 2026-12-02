@ ARM asm / BossAllyStub.s / CTRPF 3gx / Snack World Update v5 — ボススナックをボスのAIで動かす
@ 出撃生成 0x496A54 の 0x496AC4 `ldr r0,[r5,#8]` / 0x496AC8 `bl 0x3DCE6C`（CHARA_PARAM を引く）を
@   ldr pc,[pc,#-4] ; .word sw_stub_boss_spawn
@ に差し替える。r5 = 生成要求。sw_boss_spawn_param（BossAlly.cpp）で param id を置き換え、要求 +8 にも書き戻してから
@ 元の 0x3DCE6C を呼び、0x496ACC へ戻る。r0-r3 / r12 / lr は元の bl でも壊れるので守らない。
    .arm
    .section .text.bossally, "ax", %progbits
    .align 2

    .global sw_stub_boss_spawn
sw_stub_boss_spawn:
    ldr     r0, [r5, #8]
    push    {r12, lr}
    bl      sw_boss_spawn_param
    pop     {r12, lr}
    str     r0, [r5, #8]
    ldr     r12, =0x003DCE6C
    blx     r12
    ldr     pc, =0x00496ACC
    .ltorg
