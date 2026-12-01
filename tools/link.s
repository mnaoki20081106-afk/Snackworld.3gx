@ 即技発動: chained commands (0x492214, e.g. the attack after a staff charge) start at speed 1.0 (0x4923D0)
@ unless the request copies the parent's speed. cave @ 0x7921B0, replaces `add r1,sp,#0x80` at 0x492414.
@ r6 = 1: speed was not copied (s19 = 1.0). r5 = command looked up from the request (0x5CE4D0).
@ if 即技 is on and that command runs at exactly N (= a player technique sped up via record +0x918), use N too.
.arm
.syntax unified
link:
  push {r0,r1,r12,lr}
  ldr r12,=0x8B8F0B         @ 即技 ON
  ldrb r12,[r12]
  cmp r12,#0
  beq done
  cmp r6,#0
  cmpne r5,#0
  beq done
  ldr r12,=0x8B8F10         @ N (float bits)
  ldr r1,[r12]
  ldr r0,[r5,#0x5c]         @ that command's speed
  cmp r0,r1
  vmoveq s19,r1
done:
  pop {r0,r1,r12,lr}
  add r1,sp,#0x80
  bx lr
.ltorg
