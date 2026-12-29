@ エンティティ色変更: 0x3E445C（bl 0x435F58。キャラの表 64 体のうち、いる物だけ毎フレーム通る。ゲームのスレッド）の代わりに通る（中継 0x7924B4）
@ 元の処理のあと、そのキャラのモデルと手に持つ物 2 つの、メッシュごとの「掛ける色」（メッシュ+0x30、RGBA float。普段は 1）の RGB だけを書く
@ 描画 0x2686CC / 0x26A494 が材質の色にこの色を掛ける。材質の色の動き（点滅など）と透明度は触らない
@ 自分が書いた色には印（3 つとも float の下 8 ビットが 0xA5）。OFF の間も通り、印の付いた色だけを 1 に戻す
@ 1 でも印付きでもない色は、ゲームのスクリプト（0x260FD0）が付けた色なので触らない
@ r0 = 表示の記録（+0x74 モデル、+0x120 / +0x124 手に持つ物）
.arm
.arch armv6k
.section .text.entcolor,"ax",%progbits
.align 2
.global sw_entity_color
sw_entity_color:
 push {r4,r5,r6,lr}
 mov r4,r0
 ldr r12,=0x435f58
 blx r12
 mov r6,r0
 ldr r5,=sw_entity_color_state
 ldr r0,[r4,#0x74]
 bl paint
 ldr r0,[r4,#0x120]
 bl paint
 ldr r0,[r4,#0x124]
 bl paint
 mov r0,r6
 pop {r4,r5,r6,pc}

@ r0 = モデルの入れ物（0 でもよい）、r5 = 状態 { ON, r, g, b }
paint:
 cmp r0,#0
 bxeq lr
 add r1,r0,#0x100
 ldrb r1,[r1,#0x5f]           @ +0x15F 種類。13 = キャラのモデル
 cmp r1,#13
 bxne lr
 ldr r0,[r0,#0x168]
 cmp r0,#0
 bxeq lr
 push {r4-r11,lr}
 ldm r5,{r4,r5,r6,r7}         @ r4 = ON、r5-r7 = 色
 cmp r4,#0
 moveq r5,#0x3f800000
 moveq r6,r5
 moveq r7,r5
 add r8,r0,#0xf0              @ 組 6 つ（+0 先頭、+8 個数、0xC 刻み）
 mov r9,#6
1: ldr r10,[r8]
 ldrh r11,[r8,#8]
 cmp r10,#0
 moveq r11,#0
2: subs r11,r11,#1
 blo 7f
 ldr r2,[r10,#0xc]            @ 0x18 刻み: +0xC 先頭、+0x14 個数
 ldrh r3,[r10,#0x14]
 cmp r2,#0
 moveq r3,#0
3: subs r3,r3,#1
 blo 6f
 ldr r0,[r2]                  @ 0x30 刻み: +0 メッシュの先頭、+8 個数
 ldrh r1,[r2,#8]
 cmp r0,#0
 moveq r1,#0
 add r0,r0,#0x30
4: subs r1,r1,#1
 blo 5f
 ldr r12,[r0]
 ldr lr,[r0,#4]
 uxtb r12,r12
 uxtb lr,lr
 cmp r12,#0xa5
 cmpeq lr,#0xa5
 ldreqb r12,[r0,#8]
 cmpeq r12,#0xa5
 beq 8f                       @ 自分が書いた色
 cmp r4,#0
 beq 9f
 ldr r12,[r0]
 cmp r12,#0x3f800000
 ldreq r12,[r0,#4]
 cmpeq r12,#0x3f800000
 ldreq r12,[r0,#8]
 cmpeq r12,#0x3f800000
 bne 9f
8: stm r0,{r5,r6,r7}
9: add r0,r0,#0x12c
 b 4b
5: add r2,r2,#0x30
 b 3b
6: add r10,r10,#0x18
 b 2b
7: add r8,r8,#0xc
 subs r9,r9,#1
 bne 1b
 pop {r4-r11,pc}
 .ltorg
