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
