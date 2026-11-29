@ 無反動 A: replaces `cmp r1,#0` at 0x62F3E4 (BL) in the slot start handler. r1 = [slot data], r5 = action slot
@ mode 1: for the player's slots, pretend there is no per-slot data, so the movement/recoil setup is skipped
.arm
.syntax unified
a:
  push {r0,r2,r3,r12,lr}
  ldr r0,=0x8B8F0A
  ldrb r0,[r0]
  cmp r0,#1
  bne out
  push {r1}
  bl isplayerslot
  pop {r1}
  cmp r0,#0
  movne r1,#0
out:
  pop {r0,r2,r3,r12,lr}
  cmp r1,#0
  bx lr
isplayerslot:
  push {r1,lr}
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
  pop {r1,pc}
no:
  mov r0,#0
  pop {r1,pc}
.ltorg
