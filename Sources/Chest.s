@ 敵の持ち物と、回避で宝箱・アイテム（docs の「宝箱を持つ敵・回避で宝箱」）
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
.global sw_dodge_chest
sw_dodge_chest: .word 0         @ 回避で宝箱生成
.global sw_dodge_item
sw_dodge_item: .word 0          @ 回避でアイテムドロップ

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

@ ダンジョンの操作 0x4CDA20 で、技の要求 0x4E610C が通ったか見る所 0x4D1280（cmp r0,#0）の代わりに通る（中継 0x7923F8）
@ r9 = 枠（7 = 回避。B を短く押した時だけ）、r4 = 自分の記録、r5 = 戦闘。倒した時 0x42C4BC と同じ関数で落とす
.global sw_dodge_drop
sw_dodge_drop:
 cmp r0,#0
 bxeq lr
 cmp r9,#7
 bne 8f
 ldr r12,=0x804cb8              @ 地図の管理
 ldr r12,[r12]
 cmp r12,#0
 beq 8f
 push {r0,r6,r7,lr}
 sub sp,sp,#0x60                @ +0 名前、+0x28 出す物、+0x50 座標
 add r3,r4,#0x44
 vldm r3,{s0-s2}
 mov r1,#0
 vmov s3,r1
 mov r0,r4
 ldr r12,=0x4ea934              @ 落とす場所
 blx r12
 add r3,sp,#0x50
 vstm r3,{s0-s2}
 ldr r0,=sw_dodge_chest
 ldr r0,[r0]
 cmp r0,#0
 beq 1f
 ldr r2,=sw_dodge_type          @ 魔王宝箱もゲーム（0x42D4DC）と同じくそのまま 2。報酬が無い時の中身は Cheats.cpp の sMaouOpen
 ldr r2,[r2]
 mov r0,#0
 vmov s0,r0
 ldr r0,=0xbf800000             @ -1 = すぐ出す
 vmov s1,r0
 add r1,sp,#0x50
 mov r0,r5
 ldr r12,=0x4b0590              @ 宝箱を出す（戦闘, 座標, 種類）
 blx r12
1: ldr r0,=sw_dodge_item
 ldr r0,[r0]
 cmp r0,#0
 blne drop_item
 add sp,sp,#0x60
 pop {r0,r6,r7,lr}
8: cmp r0,#0
 bx lr

@ r0 = アイテム ID。落としてよい物なら ne。拾うだけの物（HP・JP の回復など。お金は残す）とドリンク・コロンは eq
item_ok:
 push {r4,lr}
 mov r4,r0
 ldr r12,=0x67a724              @ 拾うだけの物の行
 blx r12
 cmp r0,#0
 beq 1f
 ldr r0,[r0,#0x18]              @ 1 = お金
 cmp r0,#1
 moveq r0,#1
 movne r0,#0
 b 2f
1: mov r0,r4
 ldr r12,=0x679458              @ マスター
 blx r12
 cmp r0,#0
 beq 2f
 ldrb r0,[r0,#0xc]              @ 種類。0x32 = ドリンク・コロン
 subs r0,r0,#0x32
2: cmp r0,#0
 pop {r4,pc}

@ 普通の宝箱の中身 0x4D6A8C と同じ選び方。r8 = 作業場所（0x18 バイト）。戻り r0 = アイテム ID（0 = 無し）
chest_item:
 push {r4,lr}
 sub sp,sp,#8
 add r4,r8,#8
 mov r1,#0
 mov r0,r4
 ldr r12,=0x6a7f50              @ 乱数のシード
 blx r12
 mov r0,#0
 ldr r12,=0x1190a4
 blx r12
 mov r1,r0
 mov r0,r4
 ldr r12,=0x6a7f50
 blx r12
 mov r0,r4
 ldr r12,=0x6a8054
 blx r12
 mov r3,#0
 str r3,[r8]
 str r3,[sp]
 str r3,[sp,#4]
 mov r2,#0
 mov r1,r4
 mov r0,r8
 ldr r12,=0x4ed0f0
 blx r12
 ldr r0,[r8]
 add sp,sp,#8
 pop {r4,pc}

@ 壺を壊した時 0x42E8A0 と同じ: その場所の表から 1 つ選んで落とす。r5 = 戦闘、呼び出し元の sp = 上の入れ物
@ 落としてよい物（item_ok）が出るまで選び直す。32 回で出なければ、普通の宝箱の中身から選ぶ
drop_item:
 push {r4,r8,r9,lr}
 add r8,sp,#0x10
 mov r4,#64
2: cmp r4,#32
 ldrhi r12,=0x4f1430            @ 場所の表から選ぶ（0 = 無し）
 ldrls r12,=chest_item
 blx r12
 movs r7,r0
 blne item_ok
 bne 3f
 subs r4,r4,#1
 bne 2b
 pop {r4,r8,r9,pc}
3: mov r0,r7
 ldr r12,=0x67a724             @ アイテムの行（無ければ武器・服など）
 blx r12
 mov r6,r0
 add r9,r5,#0x83000
 add r9,r9,#0x31c
 mov r0,#0
 mov r1,r8
 mov r2,#9
4: str r0,[r1],#4
 subs r2,r2,#1
 bne 4b
 mov r0,r9
 ldr r12,=0x489600              @ 通し番号
 blx r12
 mov r2,r0
 ldr r1,=0x42eb2c               @ "breakItem_%u"
 mov r0,r8
 ldr r12,=0x100101              @ sprintf（Thumb）
 blx r12
 add r0,r8,#0x28
 ldr r12,=0x5d47c4
 blx r12
 mov r0,r8
 ldr r12,=0x13574c              @ 名前の crc32
 blx r12
 add r4,r8,#0x28
 str r0,[r4]
 str r7,[r4,#4]
 add r3,r8,#0x50
 ldm r3,{r0-r2}
 add r3,r4,#0xc
 stm r3,{r0-r2}
 cmp r6,#0
 movne r0,#1
 moveq r0,#3
 strb r0,[r4,#0x1d]
 ldrb r7,[r4,#0x1f]
 bic r7,r7,#5
 orr r7,r7,#0x1a
 beq 5f
 ldr r0,[r6,#0x18]              @ 1 = お金（額を決める）
 cmp r0,#1
 bne 5f
 mov r0,#10
 ldr r12,=0x4ef0a8
 blx r12
 str r0,[r4,#8]
 orr r7,r7,#0x20
5: strb r7,[r4,#0x1f]
 mov r2,#0
 vmov s0,r2
 ldr r0,=0xbf800000
 vmov s1,r0
 mov r1,r4
 mov r0,r9
 ldr r12,=0x489c9c              @ 出す
 blx r12
 cmp r0,#0
 popeq {r4,r8,r9,pc}
 ldr r1,[r4]
 mov r0,r5
 ldr r12,=0x4d8250              @ 地図の印
 blx r12
 pop {r4,r8,r9,pc}
 .ltorg
