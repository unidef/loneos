.section .text, "ax"
.global user_entry
user_entry:
    bl user_main
    mov x0, #0
    mov x8, #4
    svc #0
1:  b 1b
