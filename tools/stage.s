@ skill stage watcher: replaces `ldrb r9,[r2,#0x1D]` at 0x4E2384 (BL). r1 = owner record, r2 = request
@ when the player's skill reaches stage 3/4: pause no-recoil (0x8B8F0D=1) and notify the plugin (0x8B8F0C=1)
.arm
.syntax unified
stage:
  ldrb r9,[r2,#0x1D]
  push {r0-r3,r12,lr}
  cmp r9,#3
  cmpne r9,#4
  bne out
  ldr r12,=0x8B8F0A
  ldrb r12,[r12]
  cmp r12,#0
  beq out
  mov r3,r1
  bl getplayer
  cmp r0,#0
  beq out
  ldrsh r0,[r0]
  ldrsh r1,[r3]
  cmp r0,r1
  bne out
  ldr r3,=0x8B8F0C
  mov r1,#1
  strb r1,[r3]              @ 0x8B8F0C 技イベント
  strb r1,[r3,#1]           @ 0x8B8F0D 無反動を一時停止
out:
  pop {r0-r3,r12,pc}
getplayer:
  push {r3,lr}
  ldr r0,=0x804CA8
  ldr r0,[r0]
  cmp r0,#0
  beq 1f
  ldr r0,[r0]
  cmp r0,#0
  beq 1f
  ldr r12,=0x4CA258
  blx r12
1:
  pop {r3,pc}
.ltorg
