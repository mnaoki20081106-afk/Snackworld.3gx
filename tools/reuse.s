@ 即技発動: StartCmd 0x4E8150, when the request names an existing command (req+4 != 0), re-creates it
@ through 0x5CE8D0 with that command's speed or 1.0 when it is gone (0x4E82D8 / 0x4E8308), not with
@ record +0x918. the attack after releasing a staff charge comes this way (phase 4 motion 0x49E04C got 1.0).
@ cave @ 0x792540, replaces `vmov.f32 s0,s16` at 0x4E8334. r6 = owner record.
@ if 即技 is on and the owner's +0x918 is set (not 1.0 / 0): s0 = +0x918 (= N for the player only).
.arm
.syntax unified
reuse:
  push {r0,r1,lr}
  vmov.f32 s0,s16
  ldr r0,=0x8B8F0B          @ 即技 ON
  ldrb r0,[r0]
  cmp r0,#0
  beq done
  add r0,r6,#0x900
  ldr r0,[r0,#0x18]         @ record +0x918 (float bits)
  ldr r1,=0x3F800000
  cmp r0,r1
  cmpne r0,#0
  beq done
  vmov s0,r0
  ldr r1,=0x8B8FC8          @ log: re-created commands sped up
  ldr r0,[r1]
  add r0,r0,#1
  str r0,[r1]
done:
  pop {r0,r1,pc}
.ltorg
