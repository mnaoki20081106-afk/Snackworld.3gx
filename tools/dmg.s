@ damage cave @ 0x792C00, hooked from 0x499B20 (BL). r4 = victim record, r5 = damage info, r6 = mgr, r8 = damage
.arm
.syntax unified
dmg:
  ldr r8,[r5,#0x14]
  push {r0-r3,r12,lr}
  mrs r1,cpsr
  push {r1}
  ldr r3,=0x8B8F80          @ log
  ldr r1,[r3]
  add r1,r1,#1
  str r1,[r3]               @ +0 call count
  str r6,[r3,#4]            @ +4 r6 (mgr arg)
  str r4,[r3,#8]            @ +8 r4 (victim rec)
  str r8,[r3,#0xC]          @ +C damage
  ldrb r0,[r5,#0xA]
  strb r0,[r3,#0x10]        @ +10 type
  ldrsh r1,[r5,#8]
  strh r1,[r3,#0x12]        @ +12 attacker idx
  bl getplayer
  str r0,[r3,#0x14]         @ +14 player rec (global)
  cmp r0,#0
  beq out
  ldrsh r1,[r0]             @ player idx
  ldrsh r2,[r4]             @ victim idx
  strh r1,[r3,#0x18]
  strh r2,[r3,#0x1A]
  ldr r3,=0x8B8F00          @ flags
  cmp r1,r2
  bne notme
  @ victim is player: 被弾イベント（無反動が直後の動作開始だけ止める）
  mov r12,#1
  strb r12,[r3,#0xD]        @ 0x8B8F0D 被弾直後
  strb r12,[r3,#0xE]        @ 0x8B8F0E 被弾イベント（プラグインが時間で閉じる）
  ldrb r0,[r5,#0xA]
  cmp r0,#1
  cmpne r0,#3
  cmpne r0,#7
  bne out
  cmp r8,#0
  ble out
  ldrb r12,[r3,#3]
  cmp r12,#0
  ldrbne r12,[r5,#0x32]
  orrne r12,r12,#0x80
  strbne r12,[r5,#0x32]
  ldrb r12,[r3]
  cmp r12,#0
  movne r8,#0
  b out
notme:
  ldrb r0,[r5,#0xA]
  cmp r0,#1
  cmpne r0,#3
  cmpne r0,#7
  bne out
  cmp r8,#0
  ble out
  ldrsh r2,[r5,#8]          @ attacker idx
  cmp r2,r1
  bne out                   @ only player's own attacks
  ldrb r12,[r3,#1]
  cmp r12,#0
  ldrne r8,=999999
  bne drain
  ldr r12,[r3,#4]
  cmp r12,#0
  beq drain
  mul r2,r8,r12
  asr r8,r2,#4
  cmp r8,#1
  movlt r8,#1
drain:
  ldrb r12,[r3,#2]
  cmp r12,#0
  beq out
  ldr r0,=0x804CA8
  ldr r0,[r0]
  ldr r0,[r0]
  add r0,r0,#0x35000
  add r0,r0,#0x50
  ldr r1,=0x8B8F80
  ldr r1,[r1,#0x14]
  add r1,r1,#8
  ldr r12,=0x58BDA8
  blx r12
  cmp r0,#0
  beq out
  ldr r1,[r0,#0x4C]
  add r2,r0,#0x1000
  ldr r0,[r2,#0x96C]
  cmp r0,#0
  ble out
  add r0,r0,r8,asr #2
  cmp r0,r1
  movgt r0,r1
  str r0,[r2,#0x96C]
out:
  pop {r1}
  msr cpsr_f,r1
  pop {r0-r3,r12,lr}
  bx lr
getplayer:                  @ r0 = local player record via global mgr, or 0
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
