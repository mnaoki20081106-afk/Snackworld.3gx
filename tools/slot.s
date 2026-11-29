@ no-recoil: replaces `ldrb r0,[r5]` at 0x62F294 (BL). r5 = action slot of a movement component
@ forces state 2 (skip start processing) for the player's slots, unless paused (player is using a skill)
.arm
.syntax unified
slot:
  ldrb r0,[r5]
  push {r1-r4,r12,lr}
  ldr r1,=0x8B8F0A          @ 無反動 ON
  ldrb r1,[r1]
  cmp r1,#0
  beq out
  ldr r1,=0x8B8F0D          @ 技の最中は止める
  ldrb r1,[r1]
  cmp r1,#0
  bne out
  mov r4,r0
  bl getplayer
  cmp r0,#0
  beq restore
  ldr r0,[r0,#0x20]
  cmp r0,#0
  beq restore
  ldr r0,[r0,#0xC]          @ 移動コンポーネント
  cmp r0,#0
  beq restore
  sub r1,r5,r0
  cmp r1,#0x1000
  movlo r0,#2
  blo out
restore:
  mov r0,r4
out:
  pop {r1-r4,r12,pc}
getplayer:
  push {lr}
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
  pop {pc}
.ltorg
