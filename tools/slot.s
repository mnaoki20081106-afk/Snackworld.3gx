@ 無反動 C: replaces `ldrb r0,[r5]` at 0x62F294 (BL). r5 = action slot
@ mode 3 (0x8B8F0A == 3): force state 2 for the player's slots (skip the whole start processing)
.arm
.syntax unified
slot:
  ldrb r0,[r5]
  push {r1-r4,r12,lr}
  ldr r1,=0x8B8F0A
  ldrb r1,[r1]
  cmp r1,#3
  bne out
  mov r4,r0
  bl isplayerslot
  cmp r0,#0
  moveq r0,r4
  movne r0,#2
out:
  pop {r1-r4,r12,pc}
@ r0 = 1 if r5 is inside the player's movement component, else 0 (uses r0-r2, r12)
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
