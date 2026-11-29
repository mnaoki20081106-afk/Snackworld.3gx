@ no-recoil: replaces `ldrb r0,[r5]` at 0x62F294 (BL). r5 = action slot, r4 = action data, r9 = slot index, r10 = action set
@ forces state 2 (skip start processing) for the player's slots, only right after the player was hit (0x8B8F0D, set by the hit cave at 0x48D854)
@ also logs every start (state 1) of the player's slots to 0x8B8F40 for investigation
.arm
.syntax unified
slot:
  ldrb r0,[r5]
  push {r1-r4,r12,lr}
  ldr r1,=0x8B8F0A          @ 無反動 ON
  ldrb r1,[r1]
  cmp r1,#0
  beq out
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
  bhs restore               @ 自分のスロットではない
  cmp r4,#1                 @ 状態1（動作の開始）だけ記録
  bne decide
  ldr r1,=0x8B8F40          @ +0 回数 / +4 スロット番号 / +8 種類 [[r10+0x28]+0x30] / +C [動作データ] / +10 [動作データ+4]
  ldr r2,[r1]
  add r2,r2,#1
  str r2,[r1]
  str r9,[r1,#4]
  mvn r2,#0
  ldr r3,[r10,#0x28]
  cmp r3,#0
  ldrbne r2,[r3,#0x30]
  str r2,[r1,#8]
  ldr r3,[sp,#12]           @ 元の r4 = 動作データ
  mvn r2,#0
  cmp r3,#0
  ldrne r2,[r3]
  str r2,[r1,#0xC]
  mvn r2,#0
  cmp r3,#0
  ldrne r2,[r3,#4]
  str r2,[r1,#0x10]
decide:
  ldr r1,=0x8B8F0D          @ 被弾直後だけ固定する
  ldrb r1,[r1]
  cmp r1,#0
  beq restore
  mov r0,#2
  b out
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
