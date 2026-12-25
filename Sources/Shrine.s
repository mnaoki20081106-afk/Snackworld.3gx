@ 伏魔御廚子: 剣の3段攻撃を振ると、範囲内の敵の座標に斬撃を出し、倒れるまでダメージを入れ続ける
@ 本体はプラグインのメモリに置き、ゲームからは 2 語の中継（Cheats.cpp の sShrine…）で飛んでくる
@ ST（ゲームの bss 末尾の余白 0x8B8400〜0x8B85AB、Addr::ShrineState）:
@   +0 段（0 = 休み、1〜 = 斬る） +4 たまった垂直同期 +8 ON の印（プラグインが毎フレーム 30 を書く） +0xC 振ってからの残り
@   +0x10 斬撃の要求の控え（0xA8） +0xB8 控えたか（1 = 止まった物、2 = 飛ぶ物） +0xBC 当てる技 +0xC0 その強さ（0x34）
@   +0xF4 前の時刻 +0xFC 相手がいない段の数（16 で打ち切り、20 で終わり） +0x100 距離の表 +0x1A8 斬撃を出す順番
.arm
.arch armv6k
.fpu vfpv2
.section .text.shrine,"ax",%progbits
.align 2
.equ ST,0x8b8400
.equ IDV,0x4d5a5600        @ 見た目の斬撃の ID（+0〜15）
.equ IDD,0x4d5a5644        @ ダメージの ID（+1 = ボス即死亡。Boss.cpp）
.global sw_shrine_swing,sw_shrine_cap,sw_shrine_tick,sw_shrine_hit,sw_shrine_dmg
@ 0x5C7BF8 の push の代わり（r1 = 要求）
sw_shrine_cap:
 push {r0,r1,r4,r5,r6,lr}
 mov r4,r1
 ldr r5,=ST
 ldr r2,[r5,#0xc]
 cmp r2,#0
 ble 9f
 ldr r2,[r4]
 ldr r3,=IDV
 eor r2,r2,r3
 cmp r2,#0x100
 blo 9f                  @ 自分で出した物
 ldrb r2,[r4,#0x99]
 cmp r2,#0
 bne 9f
 bl me
 cmp r0,#0
 beq 9f
 ldrsh r0,[r0]
 ldrsh r2,[r4,#0x58]
 cmp r0,r2
 bne 9f
 ldr r0,[r4,#0x78]
 cmp r0,#0
 moveq r0,#1
 movne r0,#2
 ldr r2,[r5,#0xb8]
 cmp r0,r2
 blo 9f
 str r0,[r5,#0xb8]
 add r6,r5,#0x10
 mov r2,#0
1: ldr r3,[r4,r2]
 str r3,[r6,r2]
 add r2,r2,#4
 cmp r2,#0xa8
 blo 1b
 mov r2,#0
 mov r3,#0x70
2: str r2,[r6,r3]        @ タイマーと動き方
 add r3,r3,#4
 cmp r3,#0x8c
 blo 2b
 strb r2,[r6,#0x95]      @ 当たり判定なし
9: pop {r0,r1,r4,r5,r6,lr}
 push {r4,r5,r6,r7,r8,r9,r10,r11,lr}
 b f_5c7bfc
@ 0x4E1C88 の bl 0x4DCEB0 の代わり（戦闘の毎フレーム、r0 = 戦闘）
sw_shrine_tick:
 push {r4,r5,r6,r7,r8,r9,r10,r11,lr}
 sub sp,sp,#0x2c         @ +0 引数、+0x18 相手の指定
 mov r4,r0
 bl f_4dceb0
 ldr r5,=ST
 bl pre
 ldr r1,=0x82e9f5        @ 1 フレームの垂直同期の数
 ldrb r1,[r1]
 cmp r1,#0
 moveq r1,#1
 ldr r0,[r5,#0xc]
 subs r0,r0,r1
 movmi r0,#0
 str r0,[r5,#0xc]
 ldr r6,[r5]
 cmp r6,#0
 beq out
 ldr r0,[r5,#4]
 add r0,r0,r1
 cmp r0,#6
 subge r0,r0,#6
 str r0,[r5,#4]
 blt out
 mov r8,#0
1: mov r2,r8               @ 4 段前の斬撃を消す
 bl vid
 mov r1,r0
 ldr r0,=0x83404
 add r0,r0,r4
 mov r2,#1
 bl f_5c783c
 add r8,r8,#1
 cmp r8,#6
 blo 1b
 add r0,r6,#1
 str r0,[r5]
 ldr r0,[r5,#0xfc]
 cmp r0,#16
 bhs none
 mov r0,r4
 bl f_4ca258
 movs r7,r0
 beq none
 mov r8,#0                 @ 当てた数
 mov r9,#0                 @ 番号
 add r10,r4,#0x18000
 add r10,r10,#0x160
each:
 mvn r11,#0
 ldrsh r0,[r10]
 cmp r0,r9
 bne next
 ldrb r0,[r10,#0x617]
 ldrb r1,[r10,#0x619]
 orrs r0,r0,r1
 bne next
 mov r0,#2
 ldrsh r1,[r7]
 mov r2,r9
 bl f_4eb9b4
 cmp r0,#0
 beq next
 vldr s0,[r10,#0x44]
 vldr s1,[r7,#0x44]
 vldr s2,[r10,#0x4c]
 vldr s3,[r7,#0x4c]
 vsub.f32 s0,s0,s1
 vsub.f32 s2,s2,s3
 vmul.f32 s0,s0,s0
 vmla.f32 s0,s2,s2
 vldr s1,=0x471c4000       @ 200 * 200
 vcmp.f32 s0,s1
 vmrs APSR_nzcv,fpscr
 bpl next
 vmov r11,s0
 ldr r0,=0x35050
 add r0,r0,r4
 add r1,r10,#8
 bl f_58bda8
 cmp r0,#0
 beq next
 ldr r1,=0x196c
 ldr r0,[r0,r1]
 cmp r0,#0
 ble next
 add r8,r8,#1
 b keep
next:
 mvn r11,#0
keep:
 add r0,r5,#0x100          @ 距離の表（-1 = 対象外）
 str r11,[r0,r9,lsl #2]
 add r10,r10,#0xa70
 add r9,r9,#1
 cmp r9,#42
 blo each
 cmp r8,#0
 beq none
 mov r0,#0
 str r0,[r5,#0xfc]
 cmp r8,#24
 movhi r8,#24
 str r8,[sp,#0x20]         @ 斬る数
 ldr r0,[r5,#0x1a8]
6: cmp r0,r8
 subhs r0,r0,r8
 bhs 6b
 str r0,[sp,#0x24]         @ 斬撃を出す最初の順番
 add r0,r0,#6
 str r0,[r5,#0x1a8]
 mov r8,#0
near:                      @ 近い順に
 add r0,r5,#0x100
 mvn r1,#0
 mov r2,#0
3: ldr r3,[r0,r2,lsl #2]
 cmp r3,r1
 movlo r1,r3
 movlo r9,r2
 add r2,r2,#1
 cmp r2,#42
 blo 3b
 cmn r1,#1
 beq out
 mvn r1,#0
 str r1,[r0,r9,lsl #2]
 mov r1,#0xa70
 mul r0,r9,r1
 add r10,r4,#0x18000
 add r10,r10,#0x160
 add r10,r10,r0
 ldr r0,[r5,#0xb8]
 cmp r0,#0
 beq hit
 ldr r1,[sp,#0x20]         @ 見た目の斬撃。6 体ずつ順番に
 ldr r0,[sp,#0x24]
 subs r2,r8,r0
 addlt r2,r2,r1
 cmp r2,#6
 bhs hit
 bl vid
 add r11,r5,#0x10
 str r0,[r11]
 add r0,r10,#0x44
 ldm r0,{r0,r1,r2}
 stmib r11,{r0,r1,r2}
 add r0,r6,r6,lsl #2
 add r0,r0,r8,lsl #1
 add r0,r0,r8
 and r0,r0,#7
 sub r0,r0,#4
 vmov s0,r0
 vcvt.f32.s32 s0,s0
 vldr s1,=0x3f490fdb       @ 45 度
 vmul.f32 s0,s0,s1
 vstr s0,[r11,#0x10]
 ldr r0,=0x83404
 add r0,r0,r4
 ldrh r1,[r0,#0x1a]        @ 空きが少ないときは出さない
 cmp r1,#12
 movhs r1,r11
 blhs f_5c7bf8
hit:
 ldr r0,[r5,#0xbc]
 add r1,r5,#0xc0
 mov r2,#6
 mov r3,#0
 stm sp,{r0,r1,r2,r3}
 str r3,[sp,#0x10]
 str r3,[sp,#0x14]
 mov r0,#0x100
 str r0,[sp,#0x18]
 str r9,[sp,#0x1c]
 vldr s0,=0x3f800000
 mov r0,r4
 ldr r1,=IDD
 ldrsh r2,[r7]
 add r3,sp,#0x18
 bl f_4d64d4
 add r8,r8,#1
 cmp r8,#24
 blo near
out:
 add sp,sp,#0x2c
 pop {r4,r5,r6,r7,r8,r9,r10,r11,pc}
none:                      @ 相手がいない
 ldr r0,[r5,#0xfc]
 add r0,r0,#1
 str r0,[r5,#0xfc]
 cmp r0,#20
 movhs r0,#0
 strhs r0,[r5]
 b out
@ 0x4B64DC の beq 0x4b698c の代わり（ダメージを捨てる判定の手前。r4 = 攻撃、r5 = 受ける側の記録、r6 = 戦闘、sp+0x40 = 結果）
@ r0 / r2 / r3 は戻るときそのまま
sw_shrine_hit:
 beq f_4b698c
 ldr r1,[r4]
 ldr r12,=IDD
 cmp r1,r12
 addne r12,r12,#1
 cmpne r1,r12
 ldreqb r12,[r6,#0x28]     @ イベント中はそのまま
 tsteq r12,#8
 bne f_4b64e0
 ldr r1,[sp,#0x3c]
 cmp r1,#0
 beq f_4b698c
 ldr r1,[r1,#0x4c]
 ldr r2,=0x1999999a        @ 1/10
 umull r3,r0,r1,r2
 add r0,r0,#1
 ldr r2,[r4]
 tst r2,#1
 movne r0,r1               @ ボス即死亡は最大HPの分
 str r0,[sp,#0x48]
 mov r0,#1
 str r0,[sp,#0x10]         @ 無敵を見ない技の扱い
 strb r0,[r4,#0x55]        @ 普通の攻撃
 ldrb r0,[sp,#0x56]
 bic r0,r0,#0x24
 orr r0,r0,#8
 strb r0,[sp,#0x56]
 ldrb r0,[sp,#0x59]        @ 吸収・無効
 bic r0,r0,#0x41
 strb r0,[sp,#0x59]
 ldrh r0,[sp,#0x6c]        @ ガード・回避
 bic r0,r0,#0x88
 bic r0,r0,#0x8600
 strh r0,[sp,#0x6c]
 b f_4b6d4c
@ 0x48FD94 の vstr s27,[r4,#0x28] の代わり（r5 = 攻撃）。自分が当てた技を控える
sw_shrine_dmg:
 vstr s27,[r4,#0x28]
 push {r4,lr}
 ldrb r0,[r5,#0x55]
 cmp r0,#1
 bne 1f
 ldr r4,=ST
 ldr r0,[r4,#0xc]
 cmp r0,#0
 ble 1f
 bl me
 cmp r0,#0
 beq 1f
 ldrsh r0,[r0]
 ldrsh r1,[r5,#4]
 cmp r0,r1
 bne 1f
 add r4,r4,#0xbc
 add r1,r5,#0x10
 mov r2,#14
3: ldr r0,[r1],#4
 str r0,[r4],#4
 subs r2,r2,#1
 bne 3b
1: pop {r4,pc}
.ltorg
@ 0x4E7318 の bl 0x494754 の代わり（r2 = 行動、r4 = 出す人の記録）
sw_shrine_swing:
 push {r0,r1,r2,r3,r4,r5,r6,lr}
 ldr r5,=ST
 ldr r0,[r5,#8]
 cmp r0,#0
 ble 9f
 ldr r3,[r2]
 ldr r2,=0x808084
 ldr r6,[r2]
 cmp r3,r6
 ldrne r6,[r2,#4]
 cmpne r3,r6
 ldrne r6,[r2,#8]
 cmpne r3,r6
 bne 9f
 mov r6,r3
 bl me
 cmp r0,r4
 bne 9f
 mov r0,#60
 str r0,[r5,#0xc]
 mov r0,#0
 str r0,[r5,#0xfc]
 ldr r0,[r5]
 cmp r0,#0
 bne 9f
 mov r0,#1
 str r0,[r5]
 mvn r0,#11              @ 0.3 秒後から
 str r0,[r5,#4]
 ldr r0,[r5,#0xbc]
 cmp r0,#0
 streq r6,[r5,#0xbc]     @ まだ当てた事がないとき
 moveq r0,#0x3f800000
 streq r0,[r5,#0xcc]
9: pop {r0,r1,r2,r3,r4,r5,r6,lr}
 b f_494754
me: ldr r0,=0x804ca8     @ 自分の記録
 ldr r0,[r0]
 ldr r0,[r0]
 b f_4ca258
vid:                       @ r2 = 0〜5
 ldr r0,=IDV
 and r1,r6,#3
 add r1,r1,r1,lsl #1
 add r0,r0,r1,lsl #1
 add r0,r0,r2
 bx lr
pre:                       @ OFF にしたとき、2 秒以上戦闘が止まったとき（場面の切り替え）は打ち切る
 svc 0x28
 add r12,r5,#0xf4
 ldm r12,{r2,r3}
 stm r12,{r0,r1}
 subs r0,r0,r2
 sbc r1,r1,r3
 ldr r2,[r5,#8]
 subs r2,r2,#1
 strge r2,[r5,#8]
 cmp r1,#0
 cmpeq r0,#0x20000000
 bhs 1f
 cmp r2,#0
 bxgt lr
1: ldr r0,[r5,#0xfc]
 cmp r0,#16
 movlo r0,#16
 strlo r0,[r5,#0xfc]
 bx lr
.ltorg
@ ゲームの関数・戻り先へ（遠いので 1 語では飛べない。レジスタもフラグも変えない）
f_494754: ldr pc,[pc,#-4]
 .word 0x494754
f_4b64e0: ldr pc,[pc,#-4]
 .word 0x4b64e0
f_4b698c: ldr pc,[pc,#-4]
 .word 0x4b698c
f_4b6d4c: ldr pc,[pc,#-4]
 .word 0x4b6d4c
f_4ca258: ldr pc,[pc,#-4]
 .word 0x4ca258
f_4d64d4: ldr pc,[pc,#-4]
 .word 0x4d64d4
f_4dceb0: ldr pc,[pc,#-4]
 .word 0x4dceb0
f_4eb9b4: ldr pc,[pc,#-4]
 .word 0x4eb9b4
f_58bda8: ldr pc,[pc,#-4]
 .word 0x58bda8
f_5c783c: ldr pc,[pc,#-4]
 .word 0x5c783c
f_5c7bf8: ldr pc,[pc,#-4]
 .word 0x5c7bf8
f_5c7bfc: ldr pc,[pc,#-4]
 .word 0x5c7bfc
