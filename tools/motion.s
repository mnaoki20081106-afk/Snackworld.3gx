@ 即技発動: speed up only the skill motion, not the attack.
@ replaces `ldr r0,[r4,#0x5C]` at 0x4911F8 (BL) in CmdUseTime 0x490A40.
@ r4 = skill command object, r5 = owner record, r6 = battle mgr, r1 = live (motion request sp+0x30).
@ the value goes to motion request +0x68 (sp+0x98) -> queued by 0x5C7BF8 as the motion playback speed.
@ the attack (phase 4, 0x4A40FC) keeps reading [obj+0x5C], so its effects/beams run at normal speed.
@ if 即技 is on and the owner is the player: r0 = [obj+0x5C] * [0x8B8F10].
.arm
.syntax unified
motion:
  ldr r0,[r4,#0x5C]
  push {r0-r3,r12,lr}
  ldr r12,=0x8B8F0B         @ 即技 ON
  ldrb r12,[r12]
  cmp r12,#0
  beq out
  mov r0,r6
  ldr r12,=0x4CA258
  blx r12
  cmp r0,#0
  beq out
  ldrsh r0,[r0]             @ player idx
  ldrsh r1,[r5]             @ owner idx
  cmp r0,r1
  bne out
  ldr r12,=0x8B8F10         @ motion speed (float, written by the plugin)
  vldr s0,[r12]
  vldr s1,[sp]
  vmul.f32 s1,s1,s0
  vstr s1,[sp]
  ldr r0,=0x8B8FD0          @ log: count
  ldr r1,[r0]
  add r1,r1,#1
  str r1,[r0]
out:
  pop {r0-r3,r12,pc}
.ltorg
