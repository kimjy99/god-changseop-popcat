.section .text
.global _start
.type _start,@function
.symver libc_start_compat,__libc_start_main@GLIBC_2.2.5
_start:
    xor %ebp,%ebp
    mov %rdx,%r9
    pop %rsi
    mov %rsp,%rdx
    and $-16,%rsp
    push %rax
    push %rsp
    xor %r8d,%r8d
    xor %ecx,%ecx
    lea main(%rip),%rdi
    call *libc_start_compat@GOTPCREL(%rip)
    hlt
.size _start, .-_start
.section .note.GNU-stack,"",@progbits
