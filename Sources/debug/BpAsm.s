@ ARM / BpAsm.s / CTRPF 3gx / Snack World — ブレークポイントの入口と、別スタックでの呼び出し
@
@ 各ブレークポイントのスタブ（Breakpoints.cpp で生成）:
@   stmfd sp!, {r0-r12, lr}
@   ldr   r1, =index
@   ldr   r2, =BpCommon
@   blx   r2
@   ldmfd sp!, {r0-r12, lr}
@   <元の命令 0> <元の命令 1>
@   ldr   pc, =address + 8

    .arm
    .section .text.BpCommon, "ax", %progbits
    .global BpCommon
    .type   BpCommon, %function
@ r1 = index, sp -> 保存した r0-r12, lr（14 ワード）。フラグと VFP（d0-d15・FPSCR）を壊さずにスタブへ戻る
@ （画面の処理は C++ で VFP も使うので、ゲームが途中で持っている s0-s31 を守る）
.fpu vfp
BpCommon:
    mov     r0, sp              @ regs
    mrs     r3, cpsr
    push    {r3, r4, r5, lr}    @ [sp] = cpsr
    mov     r2, sp              @ &cpsr（編集されたら書き戻す）
    vmrs    r5, fpscr
    vpush   {d0-d15}
    mov     r4, sp
    bic     sp, sp, #7          @ C を呼ぶ前に 8 バイト境界
    bl      BpOnHit             @ void BpOnHit(u32 *regs, u32 index, u32 *cpsr)
    mov     sp, r4
    vpop    {d0-d15}
    vmsr    fpscr, r5
    pop     {r3, r4, r5, lr}
    msr     cpsr_f, r3
    bx      lr

    .section .text.BpCallOnStack, "ax", %progbits
    .global BpCallOnStack
    .type   BpCallOnStack, %function
@ void BpCallOnStack(void (*fn)(void *), void *arg, void *stackTop)
BpCallOnStack:
    push    {r4, lr}
    mov     r4, sp
    mov     sp, r2
    mov     r3, r0
    mov     r0, r1
    blx     r3
    mov     sp, r4
    pop     {r4, pc}
