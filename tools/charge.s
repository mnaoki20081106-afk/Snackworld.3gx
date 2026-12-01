@ 即技発動: staff charge. replaces BL 0x3D7988 (timer register) at 0x4AD874 (charge start 0x4AD1B0)
@ and 0x4C9DF0 (each charge stage 0x4C9C68 re-registers itself). cave @ 0x792D90.
@ timer struct: +0x10 payload (+0 = owner idx, s16), +0x20 callback, +0x28 mgr.
@ if 即技 is on, the callback is the charge stage 0x4C9C68 and the owner is the player:
@ do not register, run the stage now (handle {0,0}). the stage re-registers the next one through the
@ same cave, so the charge reaches its last stage immediately (depth = number of stages).
.arm
.syntax unified
charge:
  push {r0-r6,lr}
  ldr r12,=0x8B8F0B
  ldrb r12,[r12]
  cmp r12,#0
  beq orig
  ldr r4,[r2,#0x20]
  ldr r12,=0x4C9C68
  cmp r4,r12
  bne orig
  mov r5,r2
  mov r6,r0
  ldr r0,=0x804CA8
  ldr r0,[r0]
  cmp r0,#0
  beq orig
  ldr r0,[r0]
  cmp r0,#0
  beq orig
  ldr r12,=0x4CA258
  blx r12
  cmp r0,#0
  beq orig
  ldrsh r1,[r0]             @ player idx
  ldrsh r2,[r5,#0x10]       @ owner idx
  cmp r1,r2
  bne orig
  ldr r3,=0x8B8FC4          @ log: charge stages skipped
  ldr r1,[r3]
  add r1,r1,#1
  str r1,[r3]
  mov r1,#0
  str r1,[r6]
  str r1,[r6,#4]
  add r0,r5,#0x10
  ldr r1,[r5,#0x28]
  blx r4
  pop {r0-r6,pc}
orig:
  pop {r0-r6,lr}
  ldr pc,=0x3D7988
.ltorg
