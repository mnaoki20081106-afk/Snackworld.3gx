@ 即技発動: phase 4 (attack) 0x49CE58 looks up its command (r4) and uses [cmd+0x5C] as the speed of the
@ attack motion (0x49E018 -> request +0x68 -> 0x5C7BF8). measured on hardware: the attack after releasing a
@ staff charge reaches here with 1.0 even with reuse.s. cave @ 0x7925A0, replaces `movs r4,r0` at 0x49CE94.
@ r5 = owner record. if 即技 is on, the owner's +0x918 is set (not 1.0 / 0 = the player at N) and the command
@ still has 1.0: write +0x918 into the command, so motion / attack (atk.s) / timers see N like other skills.
.arm
.syntax unified
p4:
  push {r1,r2,lr}
  movs r4,r0
  beq out
  ldr r1,=0x8B8F0B          @ 即技 ON
  ldrb r1,[r1]
  cmp r1,#0
  beq out
  add r1,r5,#0x900
  ldr r1,[r1,#0x18]         @ owner record +0x918
  ldr r2,=0x3F800000
  cmp r1,r2
  cmpne r1,#0
  beq out
  ldr r12,[r4,#0x5c]        @ command speed
  cmp r12,r2
  streq r1,[r4,#0x5c]
out:
  movs r4,r0                @ flags for the beq that follows
  pop {r1,r2,pc}
.ltorg
