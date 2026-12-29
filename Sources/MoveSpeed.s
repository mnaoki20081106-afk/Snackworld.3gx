@ 移動速度変更: 歩く処理 0x635F7C の中、0x636B88（bl 0x6301C0 = 壁沿いに向きを直す）の代わりに通る（中継 0x792E6C）
@ r0 = キャラ+0x140（このフレームに座標へ足す量 x, y, z）。元の処理の後に倍率を掛けるだけ。
@ モーションを選ぶ値と再生の速さはもう決まった後なので、見た目の動きは普段のまま。1フレームの上限 4.2 はこの後でゲームが掛ける
.arm
.arch armv6k
.fpu vfpv2
.section .text.movespeed,"ax",%progbits
.align 2
.global sw_move_speed
sw_move_speed:
 push {r0,lr}
 ldr r12,=0x6301c0
 blx r12
 pop {r0,lr}
 ldr r1,=sw_move_scale
 vldr s0,[r1]
 vldmia r0,{s1-s3}
 vmul.f32 s1,s1,s0
 vmul.f32 s2,s2,s0
 vmul.f32 s3,s3,s0
 vstmia r0,{s1-s3}
 bx lr
 .ltorg
