@ 地図全部表示: 「今いるマスの霧を消す」呼び出し 0x3E5FBC（bl 0x406D9C）の代わりに通る（中継 0x7924D0）
@ 隠れたマスが残っていれば、スキル効果 12 番と同じ 0x405A38(地図, 0) を 1 回呼ぶ。最後に元の処理へ
.arm
.arch armv6k
.section .text.map,"ax",%progbits
.align 2
.global sw_map_reveal
sw_map_reveal:
 push {r0-r6,lr}
 mov r4,r0
 add r3,r0,#0x100
 ldrh r1,[r3,#0x30]      @ 横のマス数
 ldrh r2,[r3,#0x32]      @ 縦のマス数
 add r3,r0,#0x68         @ 12 列ずつの表（0 以外 = 隠れている）
1: subs r2,r2,#1
 bmi 9f
 mov r12,r1
2: subs r12,r12,#1
 addmi r3,r3,#0xc
 bmi 1b
 ldrb r0,[r3,r12]
 cmp r0,#0
 beq 2b
 mov r0,r4
 mov r1,#0
 ldr r12,=0x405a38
 blx r12
9: pop {r0-r6,lr}
 ldr pc,=0x406d9c
 .ltorg

@ 座標移動の間も地図を開ける: 0x3E5F8C（ldrb r0,[物体,#0x13C]。次が tst r0,#0x40 / bne で「開けない」）の代わりに通る
@ 座標を置いたフレームは bit6 が立つ（0x435F58）。座標移動（tools/move.s）で動かしたフレームだけ bit6 を無いことにする
.section .text.mapmoved,"ax",%progbits
.align 2
.global sw_map_moved
sw_map_moved:
 ldrb r0,[r0,#0x13c]
 ldr r1,=0x8b8d20
 ldr r2,[r1]
 subs r2,r2,#1
 strpl r2,[r1]
 bicpl r0,r0,#0x40
 bx lr
 .ltorg
