@ 即技発動: let the player's attacks outlive the skill.
@ cave @ 0x792E74. replaces `bl 0x5C783C` at 0x4E33D8 in the skill exit 0x4E31C0.
@ 0x5C783C(action mgr, command id, 1) stops every action object of the command
@ (the motion and the attacks made by 0x4A40FC, e.g. beams and flying slashes).
@ r4 = owner record. if 即技 is on and the owner is the player: skip it, so the attacks run to their own end.
.arm
.syntax unified
exitcave:
  push {r0-r3,r12,lr}
  ldr r12,=0x8B8F0B         @ 即技 ON
  ldrb r12,[r12]
  cmp r12,#0
  beq call
  ldr r0,=0x804CA8
  ldr r0,[r0]
  cmp r0,#0
  beq call
  ldr r0,[r0]
  cmp r0,#0
  beq call
  ldr r12,=0x4CA258
  blx r12
  cmp r0,#0
  beq call
  ldrsh r0,[r0]
  ldrsh r1,[r4]
  cmp r0,r1
  bne call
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
