@ hooked at 0x4A85E8 entry (B cave). r0=mgr r1=record r2,r3 + 2 stack args
.arm
.syntax unified
nr:
  push {r0-r3,r12,lr}
  ldr r12,=0x8B8F0A
  ldrb r12,[r12]
  cmp r12,#0
  beq run
  mov r3,r1
  bl getplayer
  cmp r0,#0
  beq run
  ldrsh r0,[r0]
  ldrsh r1,[r3]
  cmp r0,r1
  bne run
  ldr r3,=0x8B8FC8          @ log: blocked count
  ldr r1,[r3]
  add r1,r1,#1
  str r1,[r3]
  pop {r0-r3,r12,lr}
  bx lr                     @ player: no hit reaction
run:
  pop {r0-r3,r12,lr}
  push {r4-r9,lr}           @ original first instruction
  ldr pc,=0x4A85EC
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
