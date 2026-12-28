@ 出現モンスター変更: 0x4BE390（ldrb r0, [r4, #5]、0x4BDBB8 = 敵の出現要求を作る関数で、敵の ID が決まった直後）
@   r4 = 出現要求（+8 敵の ID、+0x28 種類の印）、r5 = 出現の枠 + 0x30、r8 / sl = 死神さん / 魔王宝箱の敵、sb = バトル管理 + 0x99000
@   普通に湧く敵（印が 0x40 だけ）の ID だけを、作った一覧からくじ引きで選んだ ID にする
    .arm
    .text
    .global sw_spawn_pick
    .type sw_spawn_pick, %function
sw_spawn_pick:
    push    {r0-r3, r12, lr}
    ldr     r1, [r4, #0x28]
    and     r1, r1, #0xF0
    cmp     r1, #0x40               @ 0x10 ボス、0x20 強い敵、0x80 は変えない
    bne     9f
    orrs    r1, r8, r10
    bne     9f
    cmp     r5, #0
    beq     9f
    ldrb    r1, [r5, #-0x27]        @ 枠 + 9 の 0x02 = イベントが置いた敵
    tst     r1, #2
    bne     9f
    ldr     r3, [r4, #8]
    cmp     r3, #0
    beq     9f
    sub     r1, r9, #0xA800         @ 討伐の目標（バトル管理 + 0x8E778、0x10 バイト × 8。+0 目標、+8 敵の ID）は変えない
    mov     r2, #8
1:  ldr     r0, [r1, #-0x88]
    cmp     r0, #0
    ldrne   r0, [r1, #-0x80]
    cmpne   r0, #0
    beq     2f
    cmp     r0, r3
    beq     9f
2:  add     r1, r1, #0x10
    subs    r2, r2, #1
    bne     1b
    mov     r0, r3
    ldr     r12, =0x004655E4        @ 元がボスなら変えない
    blx     r12
    cmp     r0, #0
    bne     9f
    ldr     r1, =sw_spawn_count
    ldr     r0, [r1]
    cmp     r0, #0
    beq     9f
    ldr     r12, =0x001190A4        @ ゲームの乱数（0 〜 r0 - 1）
    blx     r12
    ldr     r1, =sw_spawn_ids
    ldr     r0, [r1, r0, lsl #2]
    str     r0, [r4, #8]
9:  pop     {r0-r3, r12, lr}
    ldrb    r0, [r4, #5]            @ 元の命令
    bx      lr
    .ltorg

    .bss
    .balign 4
    .global sw_spawn_count
sw_spawn_count: .space 4
    .global sw_spawn_ids
sw_spawn_ids:   .space 160          @ 40 体（Spawn.cpp の kSpawnMax）
