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

@ 戦闘中に、自分のキャラと移動の体を消させない（消えると、同じ番号を次の敵が取り、重なって動けなくなる）
@ 入口の 1 命令 → 中継 → ここ。TownKeepChara / TownKeepBody が 1 なら、何もせずに呼び出し元へ帰る
    .global sw_town_chara
    .type sw_town_chara, %function
sw_town_chara:                  @ 0x65CE64(マップ, &番号) push {r4, lr}
    push    {r0-r3, r12, lr}
    vpush   {d0-d7}
    mov     r0, r1
    mov     r1, lr
    bl      TownKeepChara
    cmp     r0, #0
    vpop    {d0-d7}
    pop     {r0-r3, r12, lr}
    movne   r0, #0
    bxne    lr
    push    {r4, lr}
    ldr     pc, =0x0065CE68
    .ltorg
    .global sw_town_body
    .type sw_town_body, %function
sw_town_body:                   @ 0x685168(体の管理, 番号) ldr r2, [r0]
    push    {r0-r3, r12, lr}
    vpush   {d0-d7}
    mov     r0, r1
    mov     r1, lr
    bl      TownKeepBody
    cmp     r0, #0
    vpop    {d0-d7}
    pop     {r0-r3, r12, lr}
    bxne    lr
    ldr     r2, [r0]
    ldr     pc, =0x0068516C
    .ltorg
