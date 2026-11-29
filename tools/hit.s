@ hit watcher @ 0x792E00: replaces `ldrsh r1,[r5,#4]` at 0x48D854 (BL) in the hit calculation 0x48D7AC
@ r5 = hit event (+4 victim idx, +0xC attacker idx). Runs before the damage command, so it is early enough.
@ when the victim is the player: open the no-recoil window (0x8B8F0D=1) and notify the plugin (0x8B8F0E=1)
.arm
.syntax unified
hit:
  ldrsh r1,[r5,#4]
  push {r0-r3,r12,lr}
  mrs r0,cpsr
  push {r0}
  ldr r12,=0x8B8F0A         @ 無反動 ON
  ldrb r12,[r12]
  cmp r12,#0
  beq out
  bl getplayer
  cmp r0,#0
  beq out
  ldrsh r0,[r0]
  ldrsh r1,[r5,#4]
  cmp r0,r1
  bne out
  ldr r3,=0x8B8F00
  mov r1,#1
  strb r1,[r3,#0xD]         @ 被弾直後
  strb r1,[r3,#0xE]         @ 被弾イベント
out:
  pop {r0}
  msr cpsr_f,r0
  pop {r0-r3,r12,pc}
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
