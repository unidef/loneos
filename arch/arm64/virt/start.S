.section .vectors, "ax"
.align 11
.global vectors
vectors:
    b el1_sync
    .org vectors + 0x80
    b el1_irq
    .org vectors + 0x100
    b el1_fiq
    .org vectors + 0x180
    b el1_serror
    .org vectors + 0x200
    b el1_sync
    .org vectors + 0x280
    b el1_irq
    .org vectors + 0x300
    b el1_fiq
    .org vectors + 0x380
    b el1_serror
    .org vectors + 0x400
    b el0_sync
    .org vectors + 0x480
    b el0_irq
    .org vectors + 0x500
    b el0_fiq
    .org vectors + 0x580
    b el0_serror
    .org vectors + 0x600
    b el0_sync
    .org vectors + 0x680
    b el0_irq
    .org vectors + 0x700
    b el0_fiq
    .org vectors + 0x780
    b el0_serror

.section .text, "ax"
.global _start
 .extern g_smp_release_mask
 .extern smp_secondary_main
_start:
    mrs x19, mpidr_el1
    and x19, x19, #0xff

    ldr x0, =__svc_stack_top
    mov x1, #0x1000
    mul x2, x19, x1
    sub x0, x0, x2
    mov sp, x0
    msr sp_el1, x0

    mov x0, #(1 << 31)
    msr hcr_el2, x0

    mov x0, #0x3c5
    msr spsr_el2, x0

    adr x0, el1_entry
    msr elr_el2, x0
    eret

el1_entry:
    ldr x0, =vectors
    msr vbar_el1, x0
    isb

    cbz x19, el1_primary

el1_secondary_wait:
    ldr x1, =g_smp_release_mask
    ldr x2, [x1]
    mov x3, #1
    lsl x3, x3, x19
    tst x2, x3
    b.ne el1_secondary_go
    wfe
    b el1_secondary_wait

el1_secondary_go:
    mov x0, x19
    bl smp_secondary_main
1:  wfe
    b 1b

el1_primary:

    bl kernel_main
2:  b 2b

el1_sync:
    b el1_sync
el1_irq:
    b el1_irq
el1_fiq:
    b el1_fiq
el1_serror:
    b el1_serror

el0_irq:
    b el0_irq
el0_fiq:
    b el0_fiq
el0_serror:
    b el0_serror

el0_sync:
    sub sp, sp, #48
    stp x1, x2, [sp, #0]
    stp x3, x8, [sp, #16]
    str x30, [sp, #32]

    mov x3, x8
    bl c_syscall_handler

    ldr x30, [sp, #32]
    ldp x3, x8, [sp, #16]
    ldp x1, x2, [sp, #0]
    add sp, sp, #48
    eret

.global enter_user_mode
enter_user_mode:
    msr sp_el0, x0
    msr elr_el1, x1
    mov x2, #0
    msr spsr_el1, x2
    eret
