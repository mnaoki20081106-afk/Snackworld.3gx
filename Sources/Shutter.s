@ シャッターチャンス確定（docs の「シャッターチャンス確定」）。中身は ShutterChance.cpp
.arm
.arch armv6k
.fpu vfpv2
.section .text.shutter,"ax",%progbits
.align 2

@ 倒した時 0x42C580（ldrh r0,[r4]）の代わりに通る。r4 = 記録、r5 = キャラ
.global sw_shutter_defeat
sw_shutter_defeat:
 push {r1-r3,r12,lr}
 sub sp,sp,#4
 mov r0,r4
 mov r1,r5
 bl sw_shutter_on_defeat
 add sp,sp,#4
 pop {r1-r3,r12,lr}
 ldrh r0,[r4]
 bx lr

@ 近づくと始まる印を作る所 0x4CB164（ldrbne r0,[r5,#0x19]）の代わりに通る。
@ ne = 候補の物がある。r5 = 候補、r4 = バトル管理。続きは tstne r0,#1
.global sw_shutter_mark
sw_shutter_mark:
 bxeq lr
 push {r1-r3,r12,lr}
 sub sp,sp,#4
 mov r0,r5
 mov r1,r4
 bl sw_shutter_flags
 add sp,sp,#4
 pop {r1-r3,r12,lr}
 cmp sp,#0                      @ ne に戻す
 bx lr
