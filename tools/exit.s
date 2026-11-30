@ 即技発動: let the player's attacks outlive the skill, without breaking rapid fire.
@ cave @ 0x792500. replaces `bl 0x5C783C` at 0x4E33D8 in the skill exit 0x4E31C0.
@ 0x5C783C(action mgr, key, 1) stops the one action with this key = the skill's motion action
@ (and its sounds, timers and effects). r4 = owner record, r6 = key, r8 = battle mgr.
@ skip it only when 即技 is on, the owner is the player, and the motion ended by itself
@ (the chara's current motion 0x6F0A1C(mgr+0x7EA5C, record+0x10) still has this key, same test as 0x4ABDD8).
@ if the motion was overridden (rapid fire, dodge, hit), stop it as usual.
@ test: [0x8B8F30] != 0 -> skip without the natural-end check. log 0x8B8FE4 = player skill exits reaching here.
.arm
.syntax unified
exitcave:
  push {r0-r3,r12,lr}
  ldr r12,=0x8B8F0B         @ 即技 ON
  ldrb r12,[r12]
  cmp r12,#0
  beq call
  mov r0,r8
  ldr r12,=0x4CA258
  blx r12
  cmp r0,#0
  beq call
  ldrsh r0,[r0]
  ldrsh r1,[r4]
  cmp r0,r1
  bne call
  ldr r12,=0x8B8F00
  ldr r0,[r12,#0xE4]        @ 0x8B8FE4 log: player skill exits seen
  add r0,r0,#1
  str r0,[r12,#0xE4]
  ldrb r0,[r12,#0x30]       @ 0x8B8F30 test switch: 1 = never stop (ignore the natural-end check)
  cmp r0,#0
  bne skip
  ldr r0,=0x7EA5C
  add r0,r8,r0
  add r1,r4,#0x10
  ldr r12,=0x6F0A1C
  blx r12
  cmp r0,#0
  beq call
  ldr r0,[r0]
  cmp r0,r6
  bne call
skip:
  ldr r0,=0x8B8FDC          @ log: skipped
  ldr r1,[r0]
  add r1,r1,#1
  str r1,[r0]
  pop {r0-r3,r12,pc}
call:
  pop {r0-r3,r12,lr}
  ldr r12,=0x5C783C
  bx r12
.ltorg
