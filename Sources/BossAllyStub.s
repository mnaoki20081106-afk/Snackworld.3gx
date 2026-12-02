@ ARM asm / BossAllyStub.s / CTRPF 3gx / Snack World Update v5 — ボススナックをボスのAIで動かす
@ 0x565420（AI 設定を選ぶ）の 0x56544C `bl 0x4655E4` / 0x565450 `cmp r0,#0` を
@   ldr pc,[pc,#-4] ; .word sw_stub_boss_ai
@ に差し替える。r0 = [キャラ+0x28]（CHARA_PARAM id）、r4 = 記録。sw_boss_ally_lookup(r0, r4) を呼んで
@ cmp r0,#0 をして 0x565454 へ戻る。r1-r3 / r12 / lr は元の bl でも壊れるので守らない（r4-r6 は C 関数が守る）。
    .arm
    .section .text.bossally, "ax", %progbits
    .align 2

    .global sw_stub_boss_ai
sw_stub_boss_ai:
    push    {r12, lr}
    mov     r1, r4
    bl      sw_boss_ally_lookup
    pop     {r12, lr}
    cmp     r0, #0
    ldr     pc, =0x00565454
    .ltorg
