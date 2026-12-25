@ タッチワープ: 戦闘の毎フレームの呼び出し 0x4E1D14（bl 0x4AFC20）の代わりに通る（中継 0x7924D8）
@ 下画面の地図に触れた瞬間、画面→世界の逆算をして、真下に線を飛ばし、今の高さに一番近い床に置く。床が無ければ今の高さ
.arm
.arch armv6k
.fpu vfpv2
.section .bss.warp,"aw",%nobits
.align 2
prev: .space 4                @ 前のフレームのタッチの状態
.section .text.warp,"ax",%progbits
.align 2
.global sw_touch_warp
sw_touch_warp:
 push {r4-r8,lr}
 vpush {d8,d9}
 mov r4,r0
 ldr r12,=0x4afc20            @ 元の処理（s0 = 経過時間）
 blx r12
 ldr r0,=0x804c7c
 ldr r6,[r0,#0x3c]            @ [0x804CB8] 地図の管理
 ldr r0,[r0]
 cmp r0,#0
 beq 9f
 add r0,r0,#0x520             @ タッチ。+4 状態（1 = 触れた、2 = 触れている）
 ldrb r1,[r0,#4]
 ldr r3,=prev
 ldr r2,[r3]
 str r1,[r3]
 sub r1,r1,#1
 cmp r1,#2
 bhs 9f
 sub r2,r2,#1
 cmp r2,#2
 blo 9f                       @ 触れた瞬間だけ
 ldr r1,[r0,#0x98]
 tst r1,#0x4000
 addne r0,r0,#0x30
 vldr s16,[r0,#0x18]          @ 画面の x, y
 vldr s17,[r0,#0x1c]
 movs r0,r6
 beq 9f
 ldr r12,=0x46d740            @ 地図。無ければ 0
 blx r12
 cmp r0,#0
 beq 9f
 ldr r1,[r0,#0x170]
 cmp r1,#0
 beq 9f
 ldr r1,[r0,#4]               @ 地図が出ていない
 ldrb r1,[r1,#0x144]
 tst r1,#1
 bne 9f
 vldr s4,[r0,#0x178]          @ 0x405608 の逆: 世界 = (画面 + スクロール) / 倍率 + 原点
 vldr s5,[r0,#0x17c]
 add r0,r0,#0x150
 vldmia r0,{s0-s3}
 vadd.f32 s16,s16,s0
 vadd.f32 s17,s17,s1
 vdiv.f32 s16,s16,s4
 vdiv.f32 s17,s17,s5
 vadd.f32 s16,s16,s2
 vadd.f32 s17,s17,s3
 mov r0,r4
 ldr r12,=0x4ca258            @ 自分の記録
 blx r12
 cmp r0,#0
 beq 9f
 add r1,r0,#0x28
 mov r0,r6
 ldr r12,=0x65e588            @ 自分の物体
 blx r12
 movs r5,r0
 beq 9f
 sub sp,sp,#0x430             @ [sp] 件数の置き場所、+4 件数、+8 線、+0x30 結果（0x40 × 16）
 mov r0,#2                    @ 線分
 mov r1,#1                    @ 地形（キャラの足元の判定と同じ）
 vmov r2,s16
 ldr r3,=0x461c4000           @ 10000.0
 vmov r12,s17
 mov lr,#0
 str lr,[sp,#4]
 add r7,sp,#8
 stmia r7!,{r0-r3,r12}
 eor r3,r3,#0x80000000
 stmia r7,{r2,r3,r12,lr}
 add r0,sp,#4
 str r0,[sp]
 add r0,r6,#0x37000
 add r0,r0,#0x1a8
 add r1,sp,#8
 add r2,sp,#0x30
 mov r3,#16
 ldr r12,=0x6f77d8            @ 線を飛ばす
 blx r12
 ldr r3,[sp,#4]
 add r2,sp,#0x30
 vldr s18,[r5,#0x20]          @ 床が無ければ今の高さ
 vmov.f32 s6,s18
 vldr s4,[sp,#0x14]
 vmov.f32 s5,s4               @ 一番近い距離
 vadd.f32 s1,s4,s4
1: subs r3,r3,#1
 bmi 2f
 vldr s0,[r2,#0x3c]           @ 当たった位置の割合
 ldrb r1,[r2,#0x38]
 add r2,r2,#0x40
 vmov.f32 s2,s4
 vmls.f32 s2,s0,s1            @ 当たった高さ
 vsub.f32 s3,s2,s6
 vabs.f32 s3,s3
 cmp r1,#0
 bne 1b
 vcmp.f32 s3,s5
 vmrs apsr_nzcv,fpscr
 bpl 1b
 vmov.f32 s5,s3
 vmov.f32 s18,s2
 b 1b
2: add sp,sp,#0x430
 vstr s16,[r5,#0x1c]
 vstr s18,[r5,#0x20]
 vstr s17,[r5,#0x24]
 ldrb r0,[r5,#0x13c]
 orr r0,r0,#2                 @ 「ここに置いた」印
 strb r0,[r5,#0x13c]
9: vpop {d8,d9}
 pop {r4-r8,pc}
 .ltorg
