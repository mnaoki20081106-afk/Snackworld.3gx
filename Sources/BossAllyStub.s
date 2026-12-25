@ 味方にしたボスが技で戦う（中継は Sources/BossAlly.cpp）
@ スナックは共通のアクションファイルから動きを引くので、ボス技の動きが無い。ボスのスナックだけ、敵と同じく
@ 専用ファイルと再生係を使わせ（記録 +0x20 = 0）、最初のフェーズ（AI 設定・技のカテゴリ）を入れる。
@ 陣営は味方のまま。下の「flags」の所だけボスとして扱う。目印は 記録 +4 & 0xF3 = 01 で +0x20 = 0
.arm
.syntax unified
.arch armv6k
.section .text.bossally,"ax",%progbits
.align 2
.global sw_ally_model,sw_ally_setup,sw_ally_party,sw_ally_slots,sw_ally_seal,sw_ally_usable,sw_ally_dodge,sw_ally_script,sw_ally_wait,sw_ally_cancel,sw_ally_start,sw_ally_pause

@ r0 = result, r1 = manager, r2 = description, r7 = character
sw_ally_model:
 push {r4,r5,r6,lr}
 mov r4,r0
 mov r5,r1
 mov r6,r2
 ldr r0,[r7,#0x28]
 bl f_get_boss
 cmp r0,#0
 beq 1f
 mov r0,#0
 mov r1,#1
 strb r0,[r6,#0x49]      @ load act_<character>
 strb r0,[r6,#0x52]
 strb r0,[r6,#0x58]
 strb r1,[r6,#0x4a]
 mov r0,r4
 mov r1,r5
 mov r2,r6
 bl f_make_model
 ldr r0,[r4]
 cmp r0,#0
 popne {r4,r5,r6,pc}
 mov r0,#0
 mov r1,#1
 strb r1,[r6,#0x49]      @ no file: as before
 strb r0,[r6,#0x4a]
1: mov r0,r4
 mov r1,r5
 mov r2,r6
 pop {r4,r5,r6,lr}
 b f_make_model

@ r0 = record, r1 = heap, r7 = character, r11 = battle
sw_ally_setup:
 push {r0,r1,r4,r5,r6,lr}
 mov r4,r0
 ldr r0,=0x7ea5c
 add r0,r0,r11
 add r1,r4,#0x10
 bl f_get_instance
 cmp r0,#0
 ldrne r0,[r0,#8]
 cmpne r0,#0
 bne 1f
 pop {r0,r1,r4,r5,r6,lr}
 b f_make_player
1: ldr r0,[r0]
 str r0,[r4,#0x640]      @ action file to play from
 ldr r5,[r4,#4]
 orr r0,r5,#0x10
 str r0,[r4,#4]          @ boss only while the phase is set
 mov r6,#0
 ldr r0,[r7,#0x28]
 bl f_get_boss
 cmp r0,#0
 beq 2f
 ldr r1,[r0,#4]
 ldr r0,=0x999fc
 ldr r0,[r0,r11]
 cmp r0,#0
 ldrne r0,[r0,#0x10]
 cmpne r0,#0
 beq 2f
 mov r2,#0
 bl f_get_config
 cmp r0,#0
 beq 2f
 ldrh r1,[r0,#8]
 cmp r1,#0
 ldrne r0,[r0,#4]
 cmpne r0,#0
 ldrbne r6,[r0,#0xa]
2: mov r0,r11
 ldrsh r1,[r4]
 mov r2,r6
 bl f_set_phase
 ldr r0,=0x908
 ldr r0,[r0,r4]
 cmp r0,#0
 bne 3f
 mov r0,r4               @ a boss without phases
 mov r1,r7
 bl f_set_slots
3: str r5,[r4,#4]
 pop {r0,r1,r4,r5,r6,pc}

@ r8 = object (0 = none), r7 = record: the rest needs record+0x20
sw_ally_party:
 cmp r8,#0
 ldrne r0,[r7,#0x20]
 cmpne r0,#0
 beq f_party_skip
 mov r0,r8
 b f_party_next

@ \to = the record's flags (+4), 0x10 (boss) for a boss snack
.macro flags to, rec, next, op=ldrb
 push {r12}
 ldr r12,[\rec,#0x20]
 cmp r12,#0
 ldrb r12,[\rec,#4]
 andeq r12,r12,#0xf3
 cmpeq r12,#1
 \op \to,[\rec,#4]
 moveq \to,#0x10
 pop {r12}
 b \next
.endm
sw_ally_slots:  flags r0,r0,f_slots_next
sw_ally_seal:   flags r2,r1,f_seal_next
sw_ally_usable: flags r0,r0,f_usable_next,ldr
sw_ally_dodge:  flags r0,r7,f_dodge_next
sw_ally_script: flags r0,r2,f_script_next
sw_ally_wait:   flags r1,r5,f_wait_next
sw_ally_cancel: flags r0,r5,f_cancel_next
sw_ally_start:  flags r0,r4,f_start_next
sw_ally_pause:  flags r0,r4,f_pause_next,ldr
 .ltorg
f_get_boss: ldr pc,[pc,#-4]
 .word 0x4655e4
f_make_model: ldr pc,[pc,#-4]
 .word 0x5ec198
f_make_player: ldr pc,[pc,#-4]
 .word 0x42b640
f_get_instance: ldr pc,[pc,#-4]
 .word 0x6f0adc
f_get_config: ldr pc,[pc,#-4]
 .word 0x6ec7d8
f_set_phase: ldr pc,[pc,#-4]
 .word 0x4dac28
f_set_slots: ldr pc,[pc,#-4]
 .word 0x5656a0
f_party_next: ldr pc,[pc,#-4]
 .word 0x4991d8
f_party_skip: ldr pc,[pc,#-4]
 .word 0x49924c
f_slots_next: ldr pc,[pc,#-4]
 .word 0x506968
f_seal_next: ldr pc,[pc,#-4]
 .word 0x5047e4
f_usable_next: ldr pc,[pc,#-4]
 .word 0x5048ac
f_dodge_next: ldr pc,[pc,#-4]
 .word 0x5b78d0
f_script_next: ldr pc,[pc,#-4]
 .word 0x5e0170
f_wait_next: ldr pc,[pc,#-4]
 .word 0x5b6350
f_cancel_next: ldr pc,[pc,#-4]
 .word 0x5b6b00
f_start_next: ldr pc,[pc,#-4]
 .word 0x4e6b10
f_pause_next: ldr pc,[pc,#-4]
 .word 0x5b6dbc
