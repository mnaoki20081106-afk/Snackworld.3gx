@ instant attack: replaces BL 0x3D7988 (timer register) at CmdUseTime sites
@ in: r0=out handle, r1=timer sys, r2=timer struct, r3=arg
.arm
.syntax unified
skip:
  push {r0-r6,lr}
  ldr r12,=0x8B8F0B
  ldrb r12,[r12]
  cmp r12,#0
  beq orig
  ldr r4,[r2,#0x20]
  ldr r12,=0x4B5C98
  cmp r4,r12
  bne orig
  mov r5,r2
  mov r6,r0
  bl getplayer
  cmp r0,#0
  beq orig
  ldrsh r1,[r0]             @ player idx
  ldrsh r2,[r5,#0x18]       @ owner idx
  cmp r1,r2
  bne orig
  ldr r3,=0x8B8FC0          @ log: count
  ldr r1,[r3]
  add r1,r1,#1
  str r1,[r3]
  mov r1,#0
  str r1,[r6]               @ handle = {0,0} (no timer)
  str r1,[r6,#4]
  add r0,r5,#0x10           @ payload
  ldr r1,[r5,#0x28]         @ mgr
  blx r4                    @ fire callback now (delay 0)
  pop {r0-r6,pc}
orig:
  pop {r0-r6,lr}
  ldr pc,=0x3D7988
getplayer:
  push {lr}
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
  pop {pc}
.ltorg
