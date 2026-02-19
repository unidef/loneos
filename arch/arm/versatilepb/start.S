.section .vectors, "ax"
.global _start
_start:
    b reset
    b undefined
    b svc
    b prefetch_abort
    b data_abort
    b reserved
    b irq
    b fiq

.section .text, "ax"
.global reset
reset:
    cpsid i
    ldr sp, =__svc_stack_top

    mrs r0, cpsr
    bic r0, r0, #0x1f
    orr r0, r0, #0x12
    msr cpsr_c, r0
    ldr sp, =__irq_stack_top

    mrs r0, cpsr
    bic r0, r0, #0x1f
    orr r0, r0, #0x13
    msr cpsr_c, r0
    ldr sp, =__svc_stack_top

    bl kernel_main
1:  b 1b

undefined:
    b undefined

prefetch_abort:
    b prefetch_abort

data_abort:
    b data_abort

reserved:
    b reserved

fiq:
    b fiq

svc:
    b svc_handler

irq:
    b irq_handler

.global svc_handler
svc_handler:
    push {r0-r3, r12, lr}
    mov r3, r7
    bl c_syscall_handler
    add sp, sp, #4
    pop {r1-r3, r12, lr}
    subs pc, lr, #4

.global irq_handler
irq_handler:
    push {r0-r3, r12, lr}
    bl c_irq_handler
    pop {r0-r3, r12, lr}
    subs pc, lr, #4

.global enter_user_mode
enter_user_mode:
    cpsie i
    mov r2, r0
    mrs r0, cpsr
    bic r0, r0, #0x1f
    orr r0, r0, #0x10
    msr cpsr_c, r0
    mov sp, r2
    mov pc, r1
