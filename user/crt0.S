.intel_syntax noprefix
.text
.global _start
.extern main
.extern u_exit

_start:
    xor rbp, rbp
    mov rdi, [rsp]
    lea rsi, [rsp + 8]
    and rsp, -16
    call main
    mov edi, eax
    call u_exit
