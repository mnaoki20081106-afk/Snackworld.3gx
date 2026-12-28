@ 敵の持ち物と、回避で宝箱（docs の「宝箱を持つ敵・回避で宝箱」）
.arm
.arch armv6k
.fpu vfpv2
.section .data.chest,"aw",%progbits
.align 2
.global sw_carry_mode
sw_carry_mode: .word 1          @ 0 = 鍵、1 = 宝箱、2 = 魔王宝箱
.global sw_carry_kind
sw_carry_kind: .word 1          @ 落とす宝箱。ON の間は sw_carry_mode と同じ、OFF の間は 1（ゲームの普通の動き）
.global sw_dodge_type
sw_dodge_type: .word 0          @ 宝箱の種類（ゲームの番号）

@ 敵を出す要求ができた所 0x61A460（cmp r0,#0）の代わりに通る（中継 0x7923E8）。要求は呼び出し元の sp+0x10
.section .text.chest,"ax",%progbits
.align 2
.global sw_carry_spawn
sw_carry_spawn:
 cmp r0,#0
 bxeq lr
 ldr r1,[sp,#0x38]              @ 要求+0x28 キャラの印
 tst r1,#0xf0                   @ 敵だけ
 beq 9f
 ldr r2,=sw_carry_mode
 ldr r2,[r2]
 cmp r2,#0
 orrne r1,r1,#0x40000000        @ 宝箱持ち
 strne r1,[sp,#0x38]
 ldreqb r1,[sp,#0x15]           @ 要求+5 bit2 = 鍵持ち
 orreq r1,r1,#4
 streqb r1,[sp,#0x15]
9: cmp r0,#0
 bx lr

@ 倒した敵の宝箱の種類 0x42D4E0（mov r2,r8）の代わりに通る（中継 0x7923F0）。r4 = 記録、r0 / s0〜s2 = 座標
.global sw_carry_drop
sw_carry_drop:
 mov r2,r8
 ldr r1,[r4,#4]
 tst r1,#0x40000000
 bxeq lr
 push {r0,r4,r5,lr}
 mov r2,#2
 ldrb r1,[r4,#0x681]            @ もともと魔王宝箱を落とす敵
 tst r1,#0x10
 bne 1f
 ldr r1,=sw_carry_kind
 ldr r1,[r1]
 cmp r1,#2
 beq 1f
 ldr r0,[sp,#0x230]             @ 戦闘
 add r0,r0,#0x100
 ldrh r0,[r0,#0x4c]             @ 敵の宝箱の中身の表の数。無いミッションは普通の宝箱
 cmp r0,#0
 movne r2,#5
 moveq r2,#0
 b 2f
1: bl chest_reward
2: pop {r0,r4,r5,pc}

@ r2 = 2（魔王宝箱）で、ミッションの報酬が決まっていない時は 0（普通）にする
chest_reward:
 push {r2,lr}
 ldr r12,=0x4ecd48
 blx r12
 cmp r0,#0
 pop {r2,lr}
 moveq r2,#0
 bx lr

@ 回避を出した所 0x6359A0（strb r1,[r4,#0x4D8]）の代わりに通る（中継 0x7923F8）。戦闘中だけ、自分の座標に宝箱を出す
.global sw_dodge_chest
sw_dodge_chest:
 strb r1,[r4,#0x4d8]
 push {r4,r5,r6,lr}
 sub sp,sp,#0x10
 ldr r12,=0x804ca8
 ldr r0,[r12]
 ldr r1,[r12,#0x10]             @ [0x804CB8] 地図の管理
 cmp r0,#0
 cmpne r1,#0
 beq 9f
 ldr r5,[r0]
 cmp r5,#0
 beq 9f
 ldrb r0,[r5,#0xf]              @ 自分の枠
 cmp r0,#4
 bhs 9f
 mov r1,#0x2e0
 mla r0,r1,r0,r5
 add r0,r0,#0x33000
 add r0,r0,#0x7c0
 ldrsh r0,[r0,#4]               @ 自分の記録の番号
 cmp r0,#0x2a
 bhs 9f
 mov r1,#0xa70
 mla r4,r1,r0,r5
 add r4,r4,#0x18000
 add r4,r4,#0x160
 ldrsh r1,[r4]
 cmp r1,r0
 bne 9f
 add r3,r4,#0x44
 ldm r3,{r0-r2}
 stm sp,{r0-r2}
 ldr r2,=sw_dodge_type
 ldr r2,[r2]
 cmp r2,#2
 bleq chest_reward
 mov r0,#0
 vmov s0,r0
 ldr r0,=0xbf800000             @ -1 = すぐ出す
 vmov s1,r0
 mov r1,sp
 mov r0,r5
 ldr r12,=0x4b0590              @ 宝箱を出す（戦闘, 座標, 種類）
 blx r12
9: add sp,sp,#0x10
 pop {r4,r5,r6,pc}
 .ltorg
