@ 即技発動: keep the player's skill action alive after the skill ends, clean it up later.
@ cave @ 0x792200 (free .text padding before keep 0x792400).
@ the skill's motion action (0x5C783C key) also drives its slash/beam effect (moves it, ends it).
@ with ×N the skill ends early; stopping the action then cuts the effect, removing only the effect freezes it,
@ and never stopping it leaks action slots (attacks stop coming out after a while).
@ so: at the skill exit, queue (key) instead of stopping; stop it DELAY frames later from the battle update.
@ table: 0x8B8F38 8 x {u32 key, u32 frames}, 0x8B8F78 battle mgr, 0x8B8F34 u32 DELAY (written by the plugin)
@ log:   0x8B8FDC queued
.arm
.syntax unified

@ exitcave: replaces `bl 0x5C783C` at 0x4E33D8 in the skill exit 0x4E31C0.
@   r0 = action mgr (battle mgr + 0x83404), r1 = key, r2 = 1. r4 = owner record, r8 = battle mgr.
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
  push {r4-r6,lr}
  ldr r4,=0x8B8F38
  ldr r0,[r4,#0x40]         @ 0x8B8F78 battle mgr of the queued keys
  cmp r0,r8
  beq findfree
  str r8,[r4,#0x40]         @ another battle: forget the old keys
  mov r0,#0
  mov r1,#0
clr:
  str r0,[r4,r1]
  add r1,r1,#4
  cmp r1,#0x40
  blo clr
findfree:
  mov r5,#0
ff:
  ldr r0,[r4,r5]
  cmp r0,#0
  beq store
  add r5,r5,#8
  cmp r5,#0x40
  blo ff
  mov r5,#0                 @ full: stop the slot 0 key now and reuse the slot
  ldr r1,[r4]
  ldr r0,=0x83404
  add r0,r8,r0
  mov r2,#1
  ldr r12,=0x5C783C
  blx r12
store:
  ldr r1,[sp,#0x14]         @ key (saved r1 of the first push)
  str r1,[r4,r5]
  add r5,r5,#4
  ldr r0,[r4,#-4]           @ 0x8B8F34 DELAY
  cmp r0,#1
  movlt r0,#1
  str r0,[r4,r5]
  ldr r0,=0x8B8FDC          @ log: queued
  ldr r1,[r0]
  add r1,r1,#1
  str r1,[r0]
  pop {r4-r6,lr}
  pop {r0-r3,r12,pc}
call:
  pop {r0-r3,r12,lr}
  ldr r12,=0x5C783C
  bx r12

@ tick: replaces `bl 0x4AB938` at 0x4E1BF4 in the battle update (r0 = battle mgr), once per frame.
tick:
  push {r4-r8,lr}
  mov r8,r0
  ldr r12,=0x4AB938
  blx r12
  ldr r4,=0x8B8F38
  ldr r0,[r4,#0x40]
  cmp r0,r8
  bne tdone                 @ keys belong to another battle (or none)
  mov r5,#0
tl:
  ldr r6,[r4,r5]            @ key
  cmp r6,#0
  beq tnext
  add r7,r5,#4
  ldr r0,[r4,r7]
  subs r0,r0,#1
  str r0,[r4,r7]
  bgt tnext
  mov r0,#0
  str r0,[r4,r5]
  ldr r0,=0x83404
  add r0,r8,r0
  mov r1,r6
  mov r2,#1
  ldr r12,=0x5C783C
  blx r12
tnext:
  add r5,r5,#8
  cmp r5,#0x40
  blo tl
tdone:
  pop {r4-r8,pc}
.ltorg
