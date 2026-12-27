@ 座標移動＆ムーンジャンプ（カメラの向き）。cave @ 0x792770 (after the hook caves 0x792600.., before crit 0x792A00)
@   move   0x6380F4  bl 0x6F37C4 (player input)          -> bl move
@   cam    0x650314  vstr s17,[r6,#0x31C] (camera yaw)   -> b cam
@   camin1 0x6536D0  push {r4-r8,lr} (camera input)      -> b camin1   d-pad down = reset, up = zoom, left/right = turn
@   camin2 0x656EF0  push {r4-r6,lr} (camera input 2)    -> b camin2
@ link: clang --target=armv6-none-eabi -mfloat-abi=hard -c tools/move.s -o o
@       ld.lld -Ttext=0x792770 --defsym=game_input=0x6f37c4 --defsym=get_object=0x42268c --defsym=camera_next=0x650318
@              --defsym=input1_next=0x6536d4 --defsym=input2_next=0x656ef4 o
.syntax unified
.arm
.fpu vfpv2
.global _start
.equ M, 0x008B8D00
.equ HOLD, 0       @ frames to hold the camera yaw
.equ SNAP, 4       @ object whose ground snapping is off while it is moved up or down
.equ UP, 8         @ written by the plugin while the key is held, counted down here (the game itself
.equ DOWN, 12      @ only sees ZL / ZR while its extra pad connection is up)
.equ STEP, 16      @ float, per frame (plugin)
.equ RISE, 20      @ float, per frame (plugin)
.equ LOCK, 24      @ 2 = hold the camera while moving, 0 = free (plugin)
.equ MASK, 28      @ game pad bits of the modifier key (plugin; 0 = held, ~0 = not held for keys the pad does not have)
.equ MOVED, 32     @ set when we moved the player, taken by sw_map_moved (Sources/Map.s)
_start:
move:
    push {r4-r8,lr}
    mov r5,r1              @ pad
    mov r6,r2              @ out: x,z,flags
    mov r7,r3              @ model
    ldr r8,[sp,#24]        @ camera axes (right, up, back)
    ldr ip,[sp,#28]
    push {r8,ip}
    bl game_input          @ original input
    add sp,sp,#8
    ldr r3,=M
    ldr r4,[r5,#0xbc]      @ held: 0 left 1 right 2 up 3 down
    ldr r1,[r3,#MASK]
    bics r1,r1,r4
    and r4,r4,#0xf
    movne r4,#0
    ldr r1,[r3,#UP]
    subs r1,r1,#1
    strpl r1,[r3,#UP]
    orrpl r4,r4,#0x2000
    ldr r1,[r3,#DOWN]
    subs r1,r1,#1
    strpl r1,[r3,#DOWN]
    orrpl r4,r4,#0x1000
    cmp r4,#0
    ldreq r1,[r3,#SNAP]
    cmpeq r1,#0
    beq out
    add r0,r7,#0xa20
    bl get_object          @ player object
    ldr r3,=M
    cmp r0,#0
    ldrne r1,[r0,#4]
    cmpne r1,#0
    beq gone
    ldrb r1,[r0,#0x135]
    cmp r1,#0
    bne out
    ldr r2,[r3,#SNAP]
    ldrb r1,[r0,#0x13c]
    tst r4,#0x3000
    beq 1f
    tst r1,#8              @ stuck to the ground: let go while moving up or down
    bicne r1,r1,#8
    strbne r1,[r0,#0x13c]
    strne r0,[r3,#SNAP]
    ldrb r1,[r0,#0x13e]    @ one-shot snap requests
    bic r1,r1,#0x18
    strb r1,[r0,#0x13e]
    b 3f
1:  cmp r2,#0              @ released: back to how it was
    beq 3f
    mov ip,#0
    str ip,[r3,#SNAP]
    cmp r2,r0
    orreq r1,r1,#8
    strbeq r1,[r0,#0x13c]
3:  cmp r4,#0
    beq out
    vldr s8,[r3,#STEP]
    vldr s5,[r3,#RISE]
    vsub.f32 s7,s5,s5      @ 0
    vmov s6,s7             @ dy
    tst r4,#0x2000
    vaddne.f32 s6,s6,s5
    tst r4,#0x1000
    vsubne.f32 s6,s6,s5
    tst r4,#0xf
    beq stick
    vldr s0,[r8]           @ right.x
    vldr s1,[r8,#8]        @ right.z
    vmov s2,s7
    vmov s3,s7
    tst r4,#2
    vaddne.f32 s2,s2,s0
    vaddne.f32 s3,s3,s1
    tst r4,#1
    vsubne.f32 s2,s2,s0
    vsubne.f32 s3,s3,s1
    tst r4,#4              @ forward = (right.z, -right.x)
    vaddne.f32 s2,s2,s1
    vsubne.f32 s3,s3,s0
    tst r4,#8
    vsubne.f32 s2,s2,s1
    vaddne.f32 s3,s3,s0
    vmul.f32 s4,s2,s2
    vmla.f32 s4,s3,s3
    vcmp.f32 s4,s7
    vmrs apsr_nzcv,fpscr
    beq 2f
    vsqrt.f32 s4,s4
    vdiv.f32 s2,s2,s4
    vdiv.f32 s3,s3,s4
2:  vstmia r6,{s2,s3}      @ face that way, no dash / dodge
    mov r1,#0
    str r1,[r6,#8]
    ldr r2,[r3,#LOCK]
    str r2,[r3,#HOLD]
    add r2,r5,#0xbc        @ take the d-pad away from the rest of this frame: held, repeat, pressed
4:  ldr r1,[r2]
    bic r1,r1,#0xf
    str r1,[r2],#8
    sub r1,r2,r5
    cmp r1,#0xcc
    bls 4b
    b apply
stick:
    vcmp.f32 s6,s7         @ up and down together: nothing to do
    vmrs apsr_nzcv,fpscr
    beq out
    vldmia r6,{s2,s3}      @ up / down + circle pad: steer in the air
apply:
    add r1,r0,#0x1c
    vldmia r1,{s0,s1}
    vldr s4,[r1,#8]
    vmla.f32 s0,s2,s8
    vadd.f32 s1,s1,s6
    vmla.f32 s4,s3,s8
    vstmia r1,{s0,s1}
    vstr s4,[r1,#8]
    ldrb r1,[r0,#0x13c]
    orr r1,r1,#2           @ the game's own "placed here" flag
    strb r1,[r0,#0x13c]
    mov r1,#2
    str r1,[r3,#MOVED]
out:
    pop {r4-r8,pc}
gone:
    mov r1,#0
    str r1,[r3,#SNAP]
    pop {r4-r8,pc}
cam:
    ldr r1,=M
    ldr r0,[r1]
    subs r0,r0,#1
    strpl r0,[r1]
    vstrmi s17,[r6,#0x31c]
    b camera_next
camin1:
    adr ip,1f
    b camin
1:  push {r4-r8,lr}
    b input1_next
camin2:
    adr ip,1f
    b camin
1:  push {r4-r6,lr}
    b input2_next
camin:                     @ (camera, pad): hide the d-pad while the modifier key is held
    ldr r2,=M+MASK
    ldr r2,[r2]
    ldr r3,[r1,#0xbc]
    bics r2,r2,r3
    bxne ip
    push {r4-r8,lr}
    mov r4,r1
    ldr r5,[r1,#0xbc]
    ldr r6,[r1,#0xc4]
    ldr r7,[r1,#0xcc]
    bic r2,r5,#0xf
    str r2,[r1,#0xbc]
    bic r2,r6,#0xf
    str r2,[r1,#0xc4]
    bic r2,r7,#0xf
    str r2,[r1,#0xcc]
    blx ip
    str r5,[r4,#0xbc]
    str r6,[r4,#0xc4]
    str r7,[r4,#0xcc]
    pop {r4-r8,pc}
.ltorg
