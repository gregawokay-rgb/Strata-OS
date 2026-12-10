[BITS 64]

global idt_load
global keyboard_handler_asm
global mouse_handler_asm

extern keyboard_handler_main
extern mouse_handler_main

idt_load:
    lidt [rdi]
    ret

keyboard_handler_asm:
    push rax
    push rcx
    push rdx
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    sub rsp, 8

    call keyboard_handler_main

    mov al, 0x20
    out 0x20, al

    add rsp, 8
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rax
    iretq

mouse_handler_asm:
    push rax
    push rcx
    push rdx
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    sub rsp, 8

    call mouse_handler_main

    mov al, 0x20
    out 0xA0, al
    out 0x20, al

    add rsp, 8
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rax
    iretq

section .note.GNU-stack noalloc noexec nowrite progbits
