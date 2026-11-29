@ 即技発動: keep attached attacks (beams) alive when the player's skill ends early.
@ replaces `cmp r0,r6` in the skill exit 0x4E31C0 (BL):
@   0x4E3438 (chara list)  -> entry keep1, clearing code at return + 0x58 (0x4E3494)
@   0x4E3528 (snack list)  -> entry keep2, clearing code at return + 0x5C (0x4E3588)
@ r5 = attached entry, r6 = command id, r4 = owner record.
@ if the entry belongs to this command, 即技 is on and the owner is the player:
@   skip "stop effect" and "cancel timer" and jump to clearing the entry.
.arm
.syntax unified
keep1:
  cmp r0,r6
  bxne lr
  push {r0-r3,r12,lr}
  mov r3,#0x58
  b common
keep2:
  cmp r0,r6
  bxne lr
  push {r0-r3,r12,lr}
  mov r3,#0x5C
common:
  ldr r12,=0x8B8F0B         @ 即技 ON
  ldrb r12,[r12]
  cmp r12,#0
  beq normal
  bl getplayer
  cmp r0,#0
  beq normal
  ldrsh r0,[r0]
  ldrsh r1,[r4]
  cmp r0,r1
  bne normal
  ldr r0,[sp,#20]           @ 戻り先を「項目を空にする処理」へ
  add r0,r0,r3
  str r0,[sp,#20]
  ldr r0,=0x8B8FCC          @ ログ: 残した回数
  ldr r1,[r0]
  add r1,r1,#1
  str r1,[r0]
normal:
  pop {r0-r3,r12,lr}
  cmp r0,r6                 @ Z=1 で戻る（通常経路はそのまま bne を通過）
  bx lr
getplayer:
  push {r3,lr}
  ldr r0,=0x804CA8
  ldr r0,[r0]
  cmp r0,#0
  beq 1f
  ldr r0,[r0]
  cmp r0,#0
  beq 1f
  ldr r12,=0x4CA258
  blx r12
1:
  pop {r3,pc}
.ltorg
