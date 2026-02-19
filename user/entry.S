.section .text, "ax"
.global user_entry
user_entry:
    bl user_main
    mov r0, #0
    mov r7, #4
    svc #0
1:  b 1b
