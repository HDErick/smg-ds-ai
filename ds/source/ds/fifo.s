@ Inner loops of the renderer: several words per bus access, from the instruction memory.
    .syntax unified
    .arch armv5te
    .arm
    .section .itcm, "ax", %progbits
    .align 2

    .macro begin name
    .global \name
    .type \name, %function
\name:
    .endm
    .equ GXFIFO, 0x04000400

@ A rule of the real hardware that melonDS does not have: one store instruction may carry one command word and its
@ parameters, never a second command word. Otherwise commands get lost, and a polygon that misses a corner locks the 3D
@ hardware up at the next buffer swap until the power is turned off.

@ Waits until the command queue is less than half full (128 of 256). Writing to a full one halts the whole processor,
@ interrupts included, for good if the 3D hardware is stuck.
    .macro room status
7:  ldr \status, [r12, #0x200]          @ GXSTAT
    tst \status, #1 << 25
    bne 8f
    mov r11, #1 << 23
9:  ldr \status, [r12, #0x200]
    tst \status, #1 << 25
    bne 8f
    subs r11, r11, #1
    bne 9b
    bl gx_stuck
8:
    .endm

@ void fifo_words(const u32* from, u32 count)
@ any mix of commands and parameters, so each word needs a store of its own
begin fifo_words
    push {r4-r11, lr}
    ldr r12, =GXFIFO
    subs r1, r1, #8
    blt 2f
1:  tst r1, #0x38                   @ every 64 words
    bne 4f
    room r2
    tst r1, r1
4:  ldmia r0!, {r2-r8, r10}
    .irp word, r2, r3, r4, r5, r6, r7, r8, r10
    str \word, [r12]
    .endr
    subs r1, r1, #8
    bge 1b
2:  adds r1, r1, #8
3:  ldrgt r2, [r0], #4
    strgt r2, [r12]
    subsgt r1, r1, #1
    bgt 3b
    pop {r4-r11, pc}

@ const u32* fifo_strips(const u32* corners, const void* points, u32 strips)
@ a strip: count, then colour << 16 | point * 8, texture coordinates. A point: x | y << 16, z
begin fifo_strips
    push {r4-r11, lr}
    ldr r12, =GXFIFO
    ldr r3, =0x00232220             @ colour, texture coordinates, vertex
1:  room r9
    ldr r9, [r0], #4
    mov r4, #2
    str r4, [r12, #0x100]           @ GFX_BEGIN: triangle strip
2:  ldmia r0!, {r4, r5}
    mov r8, r4, lsl #16
    add r8, r1, r8, lsr #16
    mov r4, r4, lsr #16
    ldmia r8, {r6, r7}
    subs r9, r9, #1
    stmia r12, {r3-r7}
    bne 2b
    subs r2, r2, #1
    bne 1b
    pop {r4-r11, pc}

@ void fifo_triangles(const Corner* corners, u32 triangles, const void* points)
@ a corner: texture coordinates, point * 8
begin fifo_triangles
    push {r4-r11, lr}
    ldr r12, =GXFIFO
    ldr r3, =0x2322                 @ texture coordinates, vertex
1:  room r4
    .rept 3
    ldmia r0!, {r4, r5}
    add r5, r2, r5
    ldmia r5, {r5, r6}
    stmia r12, {r3-r6}
    .endr
    subs r1, r1, #1
    bne 1b
    pop {r4-r11, pc}

@ void sum_points(const u32* links, u32 count, const void* points, u32* out)
@ six links a point: weight << 16 | point * 8
begin sum_points
    push {r4-r11, lr}
    ldr r11, =0xFFFF
1:  mov r4, #128
    mov r5, #128
    mov r6, #128
    pld [r0, #32]
    .rept 6
    ldr r7, [r0], #4
    and r8, r7, r11
    add r8, r2, r8
    ldmia r8, {r8, r9}
    smlatb r4, r7, r8, r4
    smlatt r5, r7, r8, r5
    smlatb r6, r7, r9, r6
    .endr
    mov r5, r5, asr #8
    mov r4, r4, lsl #8
    mov r4, r4, lsr #16
    orr r4, r4, r5, lsl #16
    mov r5, r6, asr #8
    stmia r3!, {r4, r5}
    subs r1, r1, #1
    bne 1b
    pop {r4-r11, pc}
    .ltorg
