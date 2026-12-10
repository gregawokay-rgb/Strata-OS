bits 32
global _start
extern kernel_main
extern _bss_start
extern _bss_end

%macro SERIAL_OUT 1
mov dx, 0x3F8
mov al, %1
out dx, al
%endmacro

section .text
_start:
cli
SERIAL_OUT 'F'

; Mask all hardware interrupts on the PIC
mov al, 0xFF
out 0x21, al
out 0xA1, al

; Clear page tables and IDT area (0x1000..0x4FFF) - leaving GDT at 0x5000 safe!
mov edi, 0x1000
xor eax, eax
mov ecx, 4096
rep stosd

; Set up PML4 and PDPT mappings
mov dword [0x1000], 0x2003
mov dword [0x2000], 0x3003

; Identity map first 32MB (16 x 2MB huge pages)
mov dword [0x3000], 0x00000083
mov dword [0x3008], 0x00200083
mov dword [0x3010], 0x00400083
mov dword [0x3018], 0x00600083
mov dword [0x3020], 0x00800083
mov dword [0x3028], 0x00A00083
mov dword [0x3030], 0x00C00083
mov dword [0x3038], 0x00E00083
mov dword [0x3040], 0x01000083
mov dword [0x3048], 0x01200083
mov dword [0x3050], 0x01400083
mov dword [0x3058], 0x01600083
mov dword [0x3060], 0x01800083
mov dword [0x3068], 0x01A00083
mov dword [0x3070], 0x01C00083
mov dword [0x3078], 0x01E00083
SERIAL_OUT 'G'

; Write GDT at 0x5000 properly structured for Long Mode
mov dword [0x5000], 0x00000000
mov dword [0x5004], 0x00000000
mov dword [0x5008], 0x0000ffff
mov dword [0x500C], 0x00af9a00  ; 64-bit code descriptor (L=1)
mov dword [0x5010], 0x0000ffff
mov dword [0x5014], 0x00cf9200  ; 64-bit data descriptor

; Write GDTR pointer at 0x5020
mov word  [0x5020], 23
mov dword [0x5022], 0x00005000
mov dword [0x5026], 0x00000000

; Enable PAE in CR4
mov eax, cr4
or eax, 1 << 5
mov cr4, eax
SERIAL_OUT '1'

; Load CR3 with PML4 base
mov eax, 0x1000
mov cr3, eax
SERIAL_OUT '2'

; Enable Long Mode in EFER MSR
mov ecx, 0xC0000080
rdmsr
or eax, 1 << 8
wrmsr
SERIAL_OUT '3'

; Load GDT descriptor
lgdt [0x5020]

; Enable Paging and Protection in CR0
SERIAL_OUT '4'
mov eax, cr0
or eax, (1 << 31) | 1
mov cr0, eax
SERIAL_OUT '5'

SERIAL_OUT 'a'
mov esp, 0x90000
SERIAL_OUT 'b'
SERIAL_OUT 'c'

; Jump into 64-bit Long Mode
jmp 0x08:long_mode_start

[bits 64]
long_mode_start:
mov ax, 0x10
mov ds, ax
mov es, ax
mov fs, ax
mov gs, ax
mov ss, ax

mov rsp, 0x90000
mov rbp, 0x90000

; Setup a clean 4 KB zeroed IDT at 0x4000
mov word  [0x5030], 4095
mov qword [0x5032], 0x0000000000004000
lidt [0x5030]

; Zero .bss section before entering C code
mov rdi, _bss_start
mov rcx, _bss_end
sub rcx, rdi
xor rax, rax
rep stosb

SERIAL_OUT 'J'

call kernel_main

.hang:
cli
hlt
jmp .hang
