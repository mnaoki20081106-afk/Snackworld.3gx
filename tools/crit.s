@ crit cave @ 0x792A00, hooked from 0x48DFBC (0x48DFB0/0x48DFC0 = NOP)
.arm
.syntax unified
crit:
  movls r0,#1
  strls r0,[sp,#0x8C]
  push {r1-r3,r12,lr}
  mrs r1,cpsr
  push {r1}
  ldr r3,=0x8B8FA0
  ldr r1,[r3]
  add r1,r1,#1
  str r1,[r3]               @ +0 count
  ldr r1,[sp,#0x13C+0x18]
  str r1,[r3,#4]            @ +4 mgr arg
  str r6,[r3,#8]            @ +8 victim rec
  ldr r2,=0x8B8F08
  ldrb r2,[r2]
  cmp r2,#0
  beq out
  bl getplayer
  str r0,[r3,#0xC]          @ +C player rec
  cmp r0,#0
  beq out
  ldrsh r1,[r0]
  ldrsh r2,[r5,#4]          @ attacker idx (hit event +4; +0xC / r6 = victim)
  strh r1,[r3,#0x10]
  strh r2,[r3,#0x12]
  cmp r1,r2
  moveq r1,#1
  streq r1,[sp,#0x8C+0x18]
out:
  pop {r1}
  msr cpsr_f,r1
  pop {r1-r3,r12,lr}
  bx lr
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
