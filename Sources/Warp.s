@ タッチワープ: 戦闘の毎フレームの呼び出し 0x4E1D14（bl 0x4AFC20）の代わりに通る（中継 0x7924D8）
@ 下画面の地図に触れた瞬間に画面→世界の逆算をして覚え、離してから3フレーム後に、真下に線を飛ばして今の高さに一番近い床に置く。
@ 床が無ければ今の高さ。その間にゲームのボタン・メニューの処理が動いたら（下の3つの印）置かない
.arm
.arch armv6k
.fpu vfpv2
.section .bss.warp,"aw",%nobits
.align 2
.global sw_warp_state
sw_warp_state: .space 20      @ +0 前のフレームのタッチの状態、+4 ボタンの処理が動いた印、+8 残りフレーム、+0xC / +0x10 行き先 x, z
.section .text.warp,"ax",%progbits
.align 2
.global sw_touch_warp
sw_touch_warp:
 push {r4-r8,lr}
 vpush {d8,d9}
 mov r4,r0
 ldr r12,=0x4afc20            @ 元の処理（s0 = 経過時間）
 blx r12
 ldr r7,=0x804c7c
 ldr r6,[r7,#0x3c]            @ [0x804CB8] 地図の管理
 ldr r7,[r7]
 cmp r7,#0
 beq 9f
 ldr r5,=sw_warp_state
 add r7,r7,#0x520             @ タッチ。+4 状態（1 = 触れた、2 = 触れている）
 ldrb r1,[r7,#4]
 ldr r2,[r5]
 str r1,[r5]
 ldr r0,[r5,#8]
 sub r1,r1,#1
 cmp r1,#2
 blo 4f
 subs r0,r0,#1                @ 触れていない。離してから3フレーム待つ（ボタンの処理はこのフックより後に動く）
 bmi 3f
 str r0,[r5,#8]
 bne 9f
 ldr r1,[r5,#4]
 cmp r1,#0
 bne 3f
 cmp r6,#0
 beq 9f
 vldr s16,[r5,#0xc]
 vldr s17,[r5,#0x10]
 b 5f
3: mov r0,#0                  @ 印を消す
 str r0,[r5,#4]
 b 9f
4: sub r2,r2,#1
 cmp r2,#2
 blo 9f                       @ 触れた瞬間だけ
 mov r0,#0
 str r0,[r5,#8]
 add r0,r7,#0x1100            @ 画面の並び（+0x16FC）。一番手前が戦闘の画面の時だけ
 add r0,r0,#0xdc
 ldr r12,=0x1242d0
 blx r12
 cmp r0,#0
 beq 9f
 ldr r1,[r0,#0x164]
 cmp r1,#0
 movne r0,r1
 ldr r0,[r0]
 ldr r1,=0x7dfb38
 cmp r0,r1
 bne 9f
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
 ldr r1,[r7,#0x98]
 tst r1,#0x4000
 addne r7,r7,#0x30
 vldr s16,[r7,#0x18]          @ 画面の x, y
 vldr s17,[r7,#0x1c]
 add r0,r0,#0x150             @ 0x405608 の逆: 世界 = (画面 + スクロール) / 倍率 + 原点
 vldmia r0,{s0-s11}
 vadd.f32 s16,s16,s0
 vadd.f32 s17,s17,s1
 vdiv.f32 s16,s16,s10
 vdiv.f32 s17,s17,s11
 vadd.f32 s16,s16,s2
 vadd.f32 s17,s17,s3
 vstr s16,[r5,#0xc]
 vstr s17,[r5,#0x10]
 mov r0,#4
 str r0,[r5,#8]
 b 9f
5: mov r0,r4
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

@ 画面の部品の処理（0x6A61E8: bl 0x1364C0 の代わり。中継 0x7924E0）
.global sw_warp_part
sw_warp_part:
 push {r4,lr}
 mov r4,r0
 ldr r12,=0x1364c0
 blx r12
 cmp r0,#0
 ldrneb r0,[r4,#0x5d]
 cmpne r0,#0                  @ 0 = 押した時の処理ではない
 ldrne r0,=sw_warp_state
 strne r0,[r0,#4]
 pop {r4,pc}

@ メニューの項目を決めた時（0x664AA4: bl 0x6A62BC の代わり。中継 0x7924E8）
.global sw_warp_item
sw_warp_item:
 ldr r12,=sw_warp_state
 str r12,[r12,#4]
 ldr pc,=0x6a62bc

@ 戦闘の下画面のボタン（0x4FEB08: mov r0,r8 の代わり。中継 0x7924F0）
.global sw_warp_button
sw_warp_button:
 ldr r1,=sw_warp_state
 str r1,[r1,#4]
 mov r0,r8
 ldr pc,=0x4feb0c
 .ltorg
