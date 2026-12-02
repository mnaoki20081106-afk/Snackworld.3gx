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

@ 行動の評価 0x506878 の中、技の枠を何個見るかを決めるところ（0x506960〜）:
@   0x506964 ldrb r0,[記録+4] / 0x506968 tst r0,#3 / 0x50696C movne r8,#4 / movne r4,#0 / bne 0x50698C
@   敵側は 0x506978 から [キャラ+0x105]>>3 個。味方側は先頭の 4 個だけ → フェーズで入ったボスの技が見つからず止まる
@ 0x506968 / 0x50696C を ldr pc,[pc,#-4] ; .word sw_stub_boss_slots にし、ボスのスナックなら 24 個（全部）見る。
@ r5 = 評価の文脈（+0xC 記録、+0x10 キャラ）。
    .global sw_stub_boss_slots
sw_stub_boss_slots:
    push    {r0-r3, r12, lr}
    mov     r0, r5
    bl      sw_boss_all_slots
    cmp     r0, #0
    pop     {r0-r3, r12, lr}
    movne   r8, #24
    movne   r4, #0
    ldrne   pc, =0x0050698C
    tst     r0, #3
    movne   r8, #4
    movne   r4, #0
    ldrne   pc, =0x0050698C
    ldr     pc, =0x00506978
    .ltorg
