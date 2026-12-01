@ 即技発動: commands made by 0x492214 start at speed 1.0 (0x4923D0) unless the request copies one (r6 = 0).
@ the attack after releasing a staff charge comes out this way, so its motion ran at normal speed.
@ cave @ 0x792540, replaces `add r1,sp,#0x80` at 0x492414. stack args of 0x492214: owner record = [sp+0x1C8].
@ if 即技 is on, the speed was not copied and the owner is the player: s19 = N (same as record +0x918).
.arm
.syntax unified
link:
  push {r0-r3,r12,lr}
  ldr r12,=0x8B8F0B         @ 即技 ON
  ldrb r12,[r12]
  cmp r12,#0
  beq done
  cmp r6,#0
  beq done
  ldr r0,=0x804CA8
  ldr r0,[r0]
  cmp r0,#0
  beq done
  ldr r0,[r0]
  cmp r0,#0
  beq done
  ldr r12,=0x4CA258         @ player record
  blx r12
  cmp r0,#0
  beq done
  ldrsh r0,[r0]             @ player idx
  ldr r1,[sp,#0x1E0]        @ owner record (caller sp + 0x1C8)
  ldrsh r1,[r1]             @ owner idx
  cmp r0,r1
  bne done
  ldr r12,=0x8B8F10         @ N
  vldr s19,[r12]
  ldr r3,=0x8B8FC8          @ log: chained commands sped up
  ldr r1,[r3]
  add r1,r1,#1
  str r1,[r3]
done:
  pop {r0-r3,r12,lr}
  add r1,sp,#0x80
  bx lr
.ltorg
