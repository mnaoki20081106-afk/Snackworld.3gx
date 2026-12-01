@ 即技発動 test log: phase 4 attack motion 0x49E018 (`ldr r0,[r4,#0x5c]`, command speed -> motion request).
@ cave @ 0x792E44 (after charge.s, before atk.s 0x792E74). writes {count, owner record r5, speed} to 0x8B8FF0.
@ the plugin shows it on screen (BP/WP cannot be used together with the plugin).
.arm
.syntax unified
p4log:
  ldr r0,[r4,#0x5c]
  push {r0-r2,lr}
  ldr r1,=0x8B8FF0
  str r5,[r1,#4]
  str r0,[r1,#8]
  ldr r2,[r1]
  add r2,r2,#1
  str r2,[r1]
  pop {r0-r2,pc}
.ltorg
