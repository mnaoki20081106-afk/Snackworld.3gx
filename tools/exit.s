@ 即技発動: keep the player's slashes/beams alive past the skill end, but still clean up the motion action.
@ cave @ 0x792500.
@ exitcave: replaces `bl 0x5C783C` at 0x4E33D8 in the skill exit 0x4E31C0.
@   0x5C783C(action mgr, key, 1) stops the skill's motion action: fades/kills its effect [obj+0x34]
@   (the slash/beam visual), cancels its timer, removes it from the table (frees the slot).
@   r4 = owner record, r8 = battle mgr. if 即技 is on and the owner is the player:
@   call it with 0x8B8F31 = 1, so detach (below) keeps the effect.
@ detach: replaces `ldr r8,[r0]` at 0x5C7894 inside 0x5C783C (r5 = the action).
@   if 0x8B8F31 is set: [r5+0x34] = 0, so 0x5C783C skips the effect fade/kill (beq 0x5C7A84)
@   and only does the cleanup. the effect then plays to its own end.
@ log: 0x8B8FDC = effects kept.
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
  pop {r0-r3,r12,lr}
  push {r4,lr}              @ keep sp 8-aligned for the call
  ldr r12,=0x8B8F31
  mov r4,#1
  strb r4,[r12]
  ldr r12,=0x5C783C
  blx r12
  ldr r12,=0x8B8F31
  mov r1,#0
  strb r1,[r12]
  pop {r4,pc}
call:
  pop {r0-r3,r12,lr}
  ldr r12,=0x5C783C
  bx r12

detach:
  ldr r8,[r0]
  push {r0,r1}
  ldr r0,=0x8B8F31
  ldrb r1,[r0]
  cmp r1,#0
  beq dend
  mov r1,#0
  str r1,[r5,#0x34]
  ldr r0,=0x8B8FDC          @ log: effects kept
  ldr r1,[r0]
  add r1,r1,#1
  str r1,[r0]
dend:
  pop {r0,r1}
  bx lr
.ltorg
