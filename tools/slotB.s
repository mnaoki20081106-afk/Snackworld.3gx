@ 無反動 B: replaces `tst r0,#15` at 0x62F30C (BL) in the slot start handler. r0 = action object type, r5 = action slot
@ mode 2: for the player's slots, pretend the type is 0, so the action object (animation) is not started
.arm
.syntax unified
b:
  push {r1-r3,r12,lr}
  ldr r1,=0x8B8F0A
  ldrb r1,[r1]
  cmp r1,#2
  bne out
  push {r0}
  bl isplayerslot
  mov r1,r0
  pop {r0}
  cmp r1,#0
  movne r0,#0
out:
  pop {r1-r3,r12,lr}
  tst r0,#15
  bx lr
isplayerslot:
  push {lr}
  ldr r0,=0x804CA8
  ldr r0,[r0]
  cmp r0,#0
  beq no
  ldr r0,[r0]
  cmp r0,#0
  beq no
  ldr r12,=0x4CA258
  blx r12
  cmp r0,#0
  beq no
  ldr r0,[r0,#0x20]
  cmp r0,#0
  beq no
  ldr r0,[r0,#0xC]
  cmp r0,#0
  beq no
  sub r0,r5,r0
  cmp r0,#0x1000
  movlo r0,#1
  movhs r0,#0
  pop {pc}
no:
  mov r0,#0
  pop {pc}
.ltorg
