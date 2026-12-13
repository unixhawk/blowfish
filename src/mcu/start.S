    .section .text.start,"ax",@progbits
    .global _start
    .type _start,@function
_start:
    xor %rbp, %rbp
    mov %rsp, %rdi
    and $-16, %rsp
    call mcu_entry
    mov $231, %eax
    xor %edi, %edi
    syscall
1:
    hlt
    jmp 1b
    .size _start, .-_start
    .section .note.GNU-stack,"",@progbits
