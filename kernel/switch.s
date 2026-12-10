[BITS 64]
global switch_to

section .text
; void switch_to(cpu_regs_t *old_regs, cpu_regs_t *new_regs)
; RDI = old_regs, RSI = new_regs
switch_to:
    test rdi, rdi
    jz .load_new

    mov [rdi + 0],  rbx
    lea rax, [rsp + 8]        ; Caller RSP before `call switch_to`
    mov [rdi + 8],  rax
    mov [rdi + 16], rbp
    mov [rdi + 24], r12
    mov [rdi + 32], r13
    mov [rdi + 40], r14
    mov [rdi + 48], r15

.load_new:
    test rsi, rsi
    jz .done

    mov rbx, [rsi + 0]
    mov rsp, [rsi + 8]
    mov rbp, [rsi + 16]
    mov r12, [rsi + 24]
    mov r13, [rsi + 32]
    mov r14, [rsi + 40]
    mov r15, [rsi + 48]
    ret

.done:
    ret

section .note.GNU-stack noalloc noexec nowrite progbits
