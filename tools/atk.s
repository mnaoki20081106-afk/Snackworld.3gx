@ 即技発動: the skill runs at ×N (record +0x918), but its attacks (beams, flying slashes) run at normal speed.
@ cave @ 0x792E74. replaces `vmov.f32 s1,s17` at 0x4E2C44 in phase 4 (0x4E2B44) right before bl 0x4A40FC.
@ s17 = skill command speed [cmd+0x5C] (= +0x918 = N). s1 = speed of the attack action.
@ r5 = owner record, r7 = battle mgr. r0 = live (stored to [sp] next).
@ if 即技 is on and the owner is the player: s1 = s17 / N.
.arm
.syntax unified
atk:
  push {r0-r3,r12,lr}
  ldr r12,=0x8B8F0B         @ 即技 ON
  ldrb r12,[r12]
  cmp r12,#0
  beq normal
  mov r0,r7
  ldr r12,=0x4CA258
  blx r12
  cmp r0,#0
  beq normal
  ldrsh r0,[r0]
  ldrsh r1,[r5]
  cmp r0,r1
  bne normal
  ldr r12,=0x8B8F10         @ N (float, written by the plugin)
  vldr s0,[r12]
  vdiv.f32 s1,s17,s0
  ldr r0,=0x8B8FE0          @ log: attacks slowed back
  ldr r1,[r0]
  add r1,r1,#1
  str r1,[r0]
  pop {r0-r3,r12,pc}
normal:
  vmov.f32 s1,s17
  pop {r0-r3,r12,pc}
.ltorg
