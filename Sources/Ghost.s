@ エンティティ貫通: キャラの移動 0x438CD8 の中、0x4391D0（bl 0x438760 = ほかのキャラ64体と置物に当たる分だけ移動量を削る）の代わりに通る（中継 0x792EF4）
@ 動くのが自分の時だけ、ゲームの「重なっている間は通す」印（キャラ+0x363 の 0x20）を付けてから元の処理へ。
@ 印がある間は重なりを調べるだけで移動量を変えない。重なりが無くなると元の処理が消すので、OFF にした時に重なっていても抜け出せる
@ r1 → +0 地図の管理、+4 動くキャラ
.arm
.arch armv6k
.section .text.ghost,"ax",%progbits
.align 2
.global sw_ghost
sw_ghost:
 push {r0-r2,r4,r5,lr}
 ldm r1,{r4,r5}               @ r4 = 地図の管理、r5 = 動くキャラ
 ldr r0,=0x804cd8             @ 編成の先頭のキャラ（0x3DE8A0(0) と同じ場所）
 ldr r0,[r0]
 cmp r0,#0
 ldrne r0,[r0,#0x10]
 cmpne r0,#0
 beq 1f
 add r1,r0,#0x80
 mov r0,r4
 ldr r12,=0x65e588            @ 番号→キャラ。無ければ 0
 blx r12
 cmp r0,r5
 beq 2f
1: ldr r0,=0x804ca8           @ ダンジョン: 自分の記録 +0x28
 ldr r0,[r0]
 cmp r0,#0
 ldrne r0,[r0]
 cmpne r0,#0
 beq 3f
 ldr r12,=0x4ca258
 blx r12
 cmp r0,#0
 beq 3f
 add r1,r0,#0x28
 mov r0,r4
 ldr r12,=0x65e588
 blx r12
 cmp r0,r5
 bne 3f
2: ldrb r0,[r5,#0x363]
 orr r0,r0,#0x20
 strb r0,[r5,#0x363]
3: pop {r0-r2,r4,r5,lr}
 ldr pc,=0x438760
 .ltorg
