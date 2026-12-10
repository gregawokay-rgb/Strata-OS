[bits 16]
[org 0x7C00]

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    mov [boot_drive], dl

    mov si, msg_loading
    call print_string

    ; Read 14 batches of 64 sectors = 896 sectors (448 KB) sequentially into 0x10000..0x7FFFF
    mov cx, 14

.load_loop:
    push cx

    mov ah, 0x42
    mov dl, [boot_drive]
    mov si, dap
    int 0x13
    jc disk_error

    pop cx

    ; Advance segment by 0x0800 paragraphs (= 0x8000 bytes = 32 KB) so offset never wraps
    add word [dap_buffer_segment], 0x0800

    ; Advance starting LBA sector by 64
    add dword [dap_lba], 64
    adc dword [dap_lba + 4], 0

    loop .load_loop

    ; Enable A20 gate via port 0x92 without touching bit 0 (fast reset)
    in al, 0x92
    test al, 2
    jnz .a20_ready
    or al, 2
    and al, 0xFE
    out 0x92, al
.a20_ready:

    ; Switch to 32-bit Protected Mode and copy full 448 KB to 1MB (0x100000)
    cli
    lgdt [gdt_descriptor]
    mov eax, cr0
    or eax, 1
    mov cr0, eax

    jmp 0x08:protected_mode_start

disk_error:
    mov si, msg_error
    call print_string
.hang:
    cli
    hlt
    jmp .hang

print_string:
    lodsb
    or al, al
    jz .done
    mov ah, 0x0E
    int 0x10
    jmp print_string
.done:
    ret

align 4
dap:
    db 0x10                     ; DAP size (16 bytes)
    db 0                        ; Reserved
    dw 64                       ; Read 64 sectors (32 KB) per batch
dap_buffer_offset:
    dw 0x0000                   ; Always 0x0000
dap_buffer_segment:
    dw 0x1000                   ; Starts at 0x1000:0000 (0x10000), advances +0x0800 per batch
dap_lba:
    dq 1                        ; Start at LBA sector 1

[bits 32]
protected_mode_start:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000

    xor eax, eax
    mov al, [boot_drive]
    mov edi, eax

    ; Copy full 448 KB from 0x10000..0x7FFFF to 0x100000..0x16FFFF
    mov esi, 0x10000
    mov edi, 0x100000
    mov ecx, 114688             ; 448 KB / 4 bytes = 114,688 dwords
    cld
    rep movsd

    ; Jump to kernel entry point at 1MB (0x100000)
    jmp 0x08:0x100000

align 4
gdt_start:
    dq 0x0000000000000000
    dq 0x00cf9a000000ffff
    dq 0x00cf92000000ffff
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

boot_drive  db 0
msg_loading db 'Loading Strata OS...', 13, 10, 0
msg_error   db 'Disk read error!', 13, 10, 0

times 510-($-$$) db 0
dw 0xAA55
