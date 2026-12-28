@ 街ダンジョン化: 0x4E1BE8（bl 0x61A198 = 敵の出現の更新、r0 = 出現の管理、s0 = 経過時間）の代わりに通る（中継 0x792FF0）
    .arm
    .fpu vfpv2
    .text
    .global sw_town_spawn
    .type sw_town_spawn, %function
sw_town_spawn:
    push    {r0, r1, r2, lr}
    vpush   {d0-d7}
    bl      TownBattleStep
    vpop    {d0-d7}
    pop     {r0, r1, r2, lr}
    ldr     pc, =0x0061A198
    .ltorg

@ 戦闘中の誰かが使っている番号を、ほかの敵に配らせない（Town.cpp の TownKeepChara / TownKeepBody）
    .global sw_town_chara
    .type sw_town_chara, %function
sw_town_chara:                  @ 0x65D270 ldr r0, [r0, #4]（キャラの名前。空なら空き）。r1 = 番号、r12 = 空の名前
    ldr     r0, [r0, #4]
    push    {r0-r3, r12, lr}
    mov     r2, r12
    bl      TownKeepChara
    cmp     r0, #0
    pop     {r0-r3, r12, lr}
    movne   r0, #1              @ 空ではない名前に見せる
    ldr     pc, =0x0065D274
    .ltorg
    .global sw_town_body
    .type sw_town_body, %function
sw_town_body:                   @ 0x686214(体の管理, 種類) ldr r2, [r0]
    push    {r0-r3, r12, lr}
    bl      TownKeepBody
    pop     {r0-r3, r12, lr}
    ldr     r2, [r0]
    ldr     pc, =0x00686218
    .ltorg
