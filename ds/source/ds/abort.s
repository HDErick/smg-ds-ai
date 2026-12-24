@ Data abort handler. Loads from the cartridge window fault, because nothing is mapped there. The registers go to a
@ frame on the interrupted code's own stack, rom_fault completes the load, and execution resumes after it.
@ Frame: r0-r12, sp, lr, pc, cpsr, kind.
    .syntax unified
    .arm
    .section .itcm, "ax", %progbits
    .align 2

    .global __arm_excpt_und, __arm_excpt_pabt, __arm_excpt_dabt
__arm_excpt_und:
    ldr     sp, =g_abort_save
    stmia   sp, {r0-r2, lr}
    mov     r1, #1
    b       1f
__arm_excpt_pabt:
    ldr     sp, =g_abort_save
    stmia   sp, {r0-r2, lr}
    mov     r1, #2
    b       1f
__arm_excpt_dabt:
    sub     lr, lr, #8
    ldr     sp, =g_abort_save
    stmia   sp, {r0-r2, lr}
    mov     r1, #0
1:  mov     r2, sp
    mrs     r0, spsr
    msr     cpsr_c, #0x9F               @ system mode, interrupts off
    sub     sp, sp, #72
    str     r1, [sp, #68]
    add     r1, sp, #12
    stmia   r1, {r3-r12}
    add     r1, sp, #72
    str     r1, [sp, #52]
    str     lr, [sp, #56]
    str     r0, [sp, #64]
    ldmia   r2, {r3-r6}
    stmia   sp, {r3-r5}
    str     r6, [sp, #60]
    and     r1, r0, #0x80
    orr     r1, r1, #0x1F
    mov     r0, sp
    mov     r4, sp
    bic     sp, sp, #7
    msr     cpsr_c, r1                  @ interrupts as they were
    bl      rom_fault
    msr     cpsr_c, #0x9F
    mov     r2, r4
    ldr     r0, [r2, #64]
    ldr     r1, [r2, #60]
    ldr     lr, [r2, #56]
    ldr     sp, [r2, #52]
    msr     cpsr_c, #0x97               @ abort mode, for its saved status register
    msr     spsr_cxsf, r0
    mov     lr, r1
    ldmia   r2, {r0-r12}
    movs    pc, lr
    .pool

    .section .bss
    .align 3
g_abort_save:
    .space 16
