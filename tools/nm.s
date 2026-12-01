@ 即技発動: motions started by name from an action event (0x4E38D4 -> 0x4AB010) use the request default
@ speed 1.0 (0x5AB7A8 sets +0x68 = 1.0, nothing overrides it). on hardware the staff charge attack motion
@ stayed at normal speed although its phase-4 command motion got 15.0 (v1.0.63 log).
@ cave @ 0x792BA0, replaces `add r0,r0,r5` at 0x4AB230 (just before bl 0x5C7BF8). request at caller sp+0x18,
@ speed = sp+0x80. r4 = owner record. if 即技 is on and the owner's +0x918 is set (not 1.0 / 0): speed = +0x918.
.arm
.syntax unified
nm:
  add r0,r0,r5
  push {r0-r2,lr}
  ldr r1,=0x8B8F0B          @ 即技 ON
  ldrb r1,[r1]
  cmp r1,#0
  beq out
  add r1,r4,#0x900
  ldr r1,[r1,#0x18]         @ owner record +0x918
  ldr r2,=0x3F800000
  cmp r1,r2
  cmpne r1,#0
  beq out
  str r1,[sp,#0x90]         @ request +0x68 (caller sp + 0x80)
  ldr r2,=0x8B8FEC          @ log: named motions sped up
  ldr r0,[r2]
  add r0,r0,#1
  str r0,[r2]
out:
  pop {r0-r2,pc}
.ltorg
