@ ARM asm / SwHookStubs.s / CTRPF 3gx / Snack World Update build
@ Each patched site is replaced by:  ldr pc, [pc, #-4] ; .word stub
@ The stub records (screen, cursor index, kind), runs the 2 original instructions and jumps back.
@ Record layout: g_swCursor = { u32 screen, u32 index, u32 kind }  (kind 1 item list, 3 member list; 2 = jara holder is read from script variables, no stub)

    .arm
    .section .text.swhook, "ax", %progbits
    .align 2

    .global sw_stub_itemlist
sw_stub_itemlist:                      @ 0x47D4C8: r0 = cursor, r5 = screen
    push    {r1, r2}
    ldr     r1, =g_swCursor
    str     r5, [r1, #0]
    str     r0, [r1, #4]
    mov     r2, #1
    str     r2, [r1, #8]
    ldr     r2, [r1, #12]              @ hitsItem++
    add     r2, r2, #1
    str     r2, [r1, #12]
    pop     {r1, r2}
    add     r0, r5, r0, lsl #2         @ E0850100
    ldr     r5, [r0, #0xCD8]           @ E5905CD8
    ldr     pc, =0x0047D4D0

    .global sw_stub_member
sw_stub_member:                        @ 0x523C20: r0 = cursor, r4 = screen
    push    {r1, r2}
    ldr     r1, =g_swCursor
    str     r4, [r1, #0]
    str     r0, [r1, #4]
    mov     r2, #3
    str     r2, [r1, #8]
    ldr     r2, [r1, #16]              @ hitsMember++
    add     r2, r2, #1
    str     r2, [r1, #16]
    pop     {r1, r2}
    add     r1, r4, #0xCD0             @ E2841ECD
    add     r0, r1, r0, lsl #2         @ E0810100
    ldr     pc, =0x00523C28

    .global sw_stub_party
sw_stub_party:                         @ 0x5C2B68: r0 = cursor, r5 = screen (list class 0x5C29EC)
    push    {r1, r2}
    ldr     r1, =g_swCursor
    str     r5, [r1, #0]
    str     r0, [r1, #4]
    mov     r2, #5
    str     r2, [r1, #8]
    ldr     r2, [r1, #24]              @ hitsParty++
    add     r2, r2, #1
    str     r2, [r1, #24]
    pop     {r1, r2}
    add     r0, r5, r0, lsl #2         @ E0850100
    ldr     r5, [r0, #0xCD8]           @ E5905CD8
    ldr     pc, =0x005C2B70

    .global sw_stub_header
sw_stub_header:                        @ 0x61F924 (script command 15158): r9 = handle, r10 = sub command, r0 = container
    cmp     r10, #9                    @ 9 = only the info header asks this, once per cursor move
    bne     1f
    push    {r1, r2}
    ldr     r1, =g_swHeader
    str     r9, [r1, #0]
    ldr     r2, [r1, #4]               @ hits++
    add     r2, r2, #1
    str     r2, [r1, #4]
    pop     {r1, r2}
1:
    mov     r1, r9                     @ E1A01009
    ldr     lr, =0x0061F92C            @ EB0316B4: bl 0x6E5400
    ldr     pc, =0x006E5400

    .global sw_stub_dtor
sw_stub_dtor:                          @ 0x40F944 (common screen destructor entry): r0 = this
    ldr     r12, =g_swCursor           @ r12 / flags are free at function entry (AAPCS)
    ldr     r12, [r12]
    cmp     r12, r0
    bne     1f
    push    {r1, r2}
    ldr     r1, =g_swCursor
    mov     r2, #0
    str     r2, [r1, #0]               @ recorded screen is being destroyed -> forget it
    str     r2, [r1, #8]
    ldr     r2, [r1, #20]              @ clears++
    add     r2, r2, #1
    str     r2, [r1, #20]
    pop     {r1, r2}
1:
    push    {r4, r5, r6, lr}           @ E92D4070
    mov     r4, r0                     @ E1A04000
    ldr     pc, =0x0040F94C

    .ltorg
