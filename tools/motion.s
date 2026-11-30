@ 即技発動 v2: speed up only the wind-up. The attack and everything after it play at normal speed.
@ scratch: 0x8B8F10 float N (written by the plugin)
@          0x8B8F14 byte  pending motion object, 0x8B8F15 byte pending fire delay
@          0x8B8F18 motion object, 0x8B8F1C normal speed (int16), 0x8B8F20 command object, 0x8B8F24 fast speed (int16)
@          0x8B8F28 player idx, 0x8B8F2C player record
@ log:     0x8B8FD0 motions sped up, 0x8B8FD4 motion objects caught, 0x8B8FD8 speed restored at fire
.arm
.syntax unified

@ A: 0x4911F8 `ldr r0,[r4,#0x5C]` in CmdUseTime 0x490A40. r4 = command object, r5 = owner record, r6 = mgr.
@    motion request speed (+0x68) = [r4+0x5C] * N for the player's skill.
speedA:
  ldr r0,[r4,#0x5C]
  push {r0-r3,r12,lr}
  ldr r12,=0x8B8F0B         @ 即技 ON
  ldrb r12,[r12]
  cmp r12,#0
  beq outA
  mov r0,r6
  ldr r12,=0x4CA258
  blx r12
  cmp r0,#0
  beq outA
  ldrsh r0,[r0]
  ldrsh r1,[r5]
  cmp r0,r1
  bne outA
  ldr r12,=0x8B8F10
  vldr s0,[r12]
  vldr s1,[sp]
  vmul.f32 s1,s1,s0
  vstr s1,[sp]
  mov r0,#1
  strb r0,[r12,#4]          @ 0x8B8F14
  strb r0,[r12,#5]          @ 0x8B8F15
  str r4,[r12,#0x10]        @ 0x8B8F20
  str r1,[r12,#0x18]        @ 0x8B8F28 player idx
  str r5,[r12,#0x1C]        @ 0x8B8F2C player record
  ldr r0,[r12,#0xC0]        @ 0x8B8FD0 log
  add r0,r0,#1
  str r0,[r12,#0xC0]
outA:
  pop {r0-r3,r12,pc}

@ B: 0x4913CC `ldr r0,=0x4B5C98`. [sp+0x140] = delay until the attack. Divide it by N too.
delayB:
  push {r1,r2,lr}
  ldr r1,=0x8B8F10
  ldrb r2,[r1,#5]
  cmp r2,#0
  beq outB
  ldr r2,[r1,#0x1C]
  cmp r2,r5                 @ same owner as A
  bne outB
  mov r2,#0
  strb r2,[r1,#5]
  vldr s0,[r1]
  vldr s1,[sp,#0x14C]       @ 0x140 + 12
  vdiv.f32 s1,s1,s0
  vstr s1,[sp,#0x14C]
outB:
  ldr r0,=0x4B5C98
  pop {r1,r2,pc}

@ C: 0x5C82B0 `strh r0,[r6,#0xC4]` in 0x5C7BF8. r6 = new motion object, r0 = speed (int16).
catchC:
  strh r0,[r6,#0xC4]
  push {r1,r2,lr}
  ldr r1,=0x8B8F10
  ldrb r2,[r1,#4]
  cmp r2,#0
  beq outC
  ldrsh r2,[r4,#0x58]       @ request owner idx
  push {r3}
  ldr r3,[r1,#0x18]
  cmp r2,r3
  pop {r3}
  bne outC
  mov r2,#0
  strb r2,[r1,#4]
  str r6,[r1,#8]            @ 0x8B8F18
  str r0,[r1,#0x14]         @ 0x8B8F24
  vpush {s0,s1}
  vmov s0,r0
  vcvt.f32.s32 s0,s0
  vldr s1,[r1]
  vdiv.f32 s0,s0,s1
  vmov.f32 s1,#0.5
  vadd.f32 s0,s0,s1
  vcvt.s32.f32 s0,s0
  vmov r2,s0
  str r2,[r1,#0xC]          @ 0x8B8F1C
  vpop {s0,s1}
  ldr r2,[r1,#0xC4]         @ 0x8B8FD4 log
  add r2,r2,#1
  str r2,[r1,#0xC4]
outC:
  pop {r1,r2,pc}

@ D: 0x4B60A8 `strb r1,[r5,#0x6A]` in the timer callback 0x4B5C98 (attack-pending bit set). r5 = command object.
@    if it is the tracked command and the motion object still has the fast speed, put the normal speed back.
restoreD:
  strb r1,[r5,#0x6A]
  push {r0-r3,lr}
  ldr r3,=0x8B8F10
  ldr r0,[r3,#0x10]         @ command object
  cmp r0,r5
  bne outD
  ldr r0,[r3,#8]            @ motion object
  cmp r0,#0
  beq clearD
  ldrh r1,[r0,#0xC4]
  ldr r2,[r3,#0x14]
  uxth r2,r2
  cmp r1,r2
  bne clearD
  ldr r2,[r3,#0xC]
  strh r2,[r0,#0xC4]
  ldr r2,[r3,#0xC8]         @ 0x8B8FD8 log
  add r2,r2,#1
  str r2,[r3,#0xC8]
clearD:
  mov r0,#0
  str r0,[r3,#8]
  str r0,[r3,#0x10]
outD:
  pop {r0-r3,pc}
.ltorg
