@ チャージ不要: 技の入力 0x4E610C の中、タメを始める所 0x4E6EA0（strb sl,[sp,#0x51]。sl = 1 = タメ開始）の代わりに通る（中継 0x792E64）
@ タメのある技を自分が押した時は、離した時（0x4E6B98〜）と同じく 種類 3 = 発射、技 = 0x6EB438(技の表, 技, 段階 2) にする
@ r4 = 記録、r5 = 技 ID、r7 = 狙う相手の数、r8 = 技。r5 と sl はこの後のゲームのコードが使う
.arm
.arch armv6k
.section .text.charge,"ax",%progbits
.align 2
.global sw_charge_fire
sw_charge_fire:
 ldr r0,[r8,#4]          @ 次の段階の技
 cmp r0,#0
 beq 9f
 push {r4,lr}
 ldrsh r0,[r4]
 mov r1,#0
 ldr r12,=0x4f647c       @ 自分か
 blx r12
 cmp r0,#0
 beq 8f
 cmp r7,#0               @ 相手が要る技で、相手がいない: 離した時と同じく何もしない
 bne 1f
 ldrb r0,[r8,#0x40]
 cmp r0,#0
 beq 1f
 ldrb r0,[r8,#0x38]
 tst r0,#2
 bne 1f
 pop {r4,lr}
 ldr pc,=0x4e6864
1: ldr r0,[sp,#0x8c]     @ 戦闘（元の [sp,#0x84]）
 ldr r12,=0x6e12b4
 blx r12
 cmp r0,#0
 beq 8f
 ldr r1,[r8]
 mov r2,#2
 ldr r12,=0x6eb438
 blx r12
 cmp r0,#0
 movne r5,r0
 mov r0,#3
 strb r0,[sp,#0x59]
 pop {r4,pc}
8: pop {r4,lr}
9: strb sl,[sp,#0x51]
 bx lr
 .ltorg
