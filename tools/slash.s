@ 通常攻撃斬撃になる: 斬撃のエフェクトの読み込み
@ data 0x8B8D40: +0 読み込み済みのキャラ（ビット）、+4 待ちフレーム
@ cave .scan 0x792380〜0x7923E7、.doload 0x7921A8〜0x7921FB。.load 0x49F0D4 と .free 0x4CC908 は元の処理をその場で書き換える
@ as slash.s -o s.o
@ ld -e 0 --section-start=.load=0x49f0d4 --section-start=.free=0x4cc908 --section-start=.scan=0x792380 --section-start=.doload=0x7921a8
@    --defsym f_4cc980=0x4cc980 --defsym f_4ccdc4=0x4ccdc4 --defsym f_4a1170=0x4a1170 --defsym f_49f160=0x49f160 s.o
.arm
.arch armv6
.text
.equ DATA,0x8b8d40
.equ TBL,0x808084
.section .load,"ax"            @ 0x49F0D4: キャラの読み込みの終わり（r8 = 番号）
 ldr r4,=DATA
 ldr r0,[r4]
 mov r1,#1
 bic r0,r0,r1,lsl r8
 str r0,[r4]
 mov r0,#0
 str r0,[r4,#4]
 pop {r4,r5,r6,r7,r8,r9,r10,pc}
.ltorg
.section .free,"ax"            @ 0x4CC908: キャラの解放の終わり（r7 = 番号）
 ldr r4,=DATA
 ldr r0,[r4]
 mov r1,#1
 tst r0,r1,lsl r7
 beq 9f
 bic r0,r0,r1,lsl r7
 str r0,[r4]
 ldr r8,=0x804ca8
 ldr r8,[r8]
 ldr r8,[r8]
 ldr r5,.+0x4C            @ 元からある定数 0x4CC97C
 mov r4,#0
1: ldr r1,[r5,r4,lsl #2]
 mov r2,r7
 mov r0,r8
 bl f_4cc980
 ldr r1,[r5,r4,lsl #2]
 mvn r2,#0
 mov r0,r8
 bl f_4ccdc4
 add r4,r4,#1
 cmp r4,#3
 blo 1b
9: pop {r4,r5,r6,r7,r8,pc}
.ltorg
.section .scan,"ax"            @ 0x4E1C24 の bl 0x4A1170 の代わり（戦闘の毎フレーム、r0 = 戦闘）
 push {r4,r5,r6,r7,r8,lr}
 mov r4,r0
 bl f_4a1170
 ldr r5,=DATA
 ldr r6,[r5]
 mov r7,#0
 add r0,r4,#0x18000
 add r0,r0,#0x160
 mov r1,#1
1: ldrsh r2,[r0]
 cmn r2,#1
 ldrneb r2,[r0,#4]
 tstne r2,#3
 orrne r7,r7,r1
 add r0,r0,#0xa70
 lsls r1,r1,#1
 bne 1b
 bics r7,r7,r6
 ldr r0,[r5,#4]
 addne r0,r0,#1
 moveq r0,#0
 str r0,[r5,#4]
 cmp r0,#60
 bhs doload
 pop {r4,r5,r6,r7,r8,pc}
.ltorg
.section .doload,"ax"
doload:
 orr r6,r6,r7
 str r6,[r5]
 mov r0,#0
 str r0,[r5,#4]
 ldr r6,=TBL
 mov r5,#0
2: tst r7,#1
 beq 4f
 mov r8,#0
3: ldr r1,[r6,r8]
 mov r2,r5
 mov r0,r4
 bl f_49f160
 add r8,r8,#4
 cmp r8,#12
 blo 3b
4: add r5,r5,#1
 lsrs r7,r7,#1
 bne 2b
 pop {r4,r5,r6,r7,r8,pc}
.ltorg
