import struct
import sys

# Minimal x86_64 machine code:
#   mov eax, 3      ; SYS_YIELD
#   int 0x80
#   mov eax, 1      ; SYS_EXIT
#   int 0x80
#   hlt
CODE = bytes([
    0xB8, 0x04, 0x00, 0x00, 0x00, 0x48, 0xBE, 0x9D,
    0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0xBA,
    0x19, 0x00, 0x00, 0x00, 0xCD, 0x80, 0xB8, 0x03,
    0x00, 0x00, 0x00, 0xCD, 0x80, 0xB8, 0x01, 0x00,
    0x00, 0x00, 0xCD, 0x80, 0xF4, 0x48, 0x65, 0x6C,
    0x6C, 0x6F, 0x20, 0x66, 0x72, 0x6F, 0x6D, 0x20,
    0x52, 0x69, 0x6E, 0x67, 0x2D, 0x33, 0x20, 0x45,
    0x4C, 0x46, 0x36, 0x34, 0x21, 0x0A,
])

def build_elf64(code: bytes, base_vaddr: int = 0x00400000) -> bytes:
    ehdr_size = 64
    phdr_size = 56
    code_offset = ehdr_size + phdr_size
    entry = base_vaddr + code_offset
    filesz = len(code)
    memsz = len(code)

    # Elf64_Ehdr (64 bytes)
    e_ident = (
        b"\x7fELF"
        + bytes([2, 1, 1, 0])  # 64-bit, little-endian, ELF v1, SYSV ABI
        + b"\x00" * 8
    )
    ehdr = struct.pack(
        "<16sHHIQQQIHHHHHH",
        e_ident,
        2,              # e_type = ET_EXEC
        0x3E,           # e_machine = EM_X86_64
        1,              # e_version = EV_CURRENT
        entry,          # e_entry
        ehdr_size,      # e_phoff
        0,              # e_shoff
        0,              # e_flags
        ehdr_size,      # e_ehsize
        phdr_size,      # e_phentsize
        1,              # e_phnum
        0,              # e_shentsize
        0,              # e_shnum
        0,              # e_shstrndx
    )

    # Elf64_Phdr (56 bytes)
    phdr = struct.pack(
        "<IIQQQQQQ",
        1,              # p_type = PT_LOAD
        0x7,            # p_flags = PF_R | PF_W | PF_X
        0,              # p_offset (map header + code together)
        base_vaddr,     # p_vaddr
        base_vaddr,     # p_paddr
        code_offset + filesz,
        code_offset + memsz,
        0x1000,         # p_align
    )

    return ehdr + phdr + code

def build_spk(out_path: str, name: str, entry_file: str, payload: bytes, flags: int = 1) -> None:
    hdr_size = 4 + 2 + 2 + 32 + 32 + 4 + 4  # 80 bytes
    name_b = name.encode("ascii")[:31].ljust(32, b"\x00")
    entry_b = entry_file.encode("ascii")[:31].ljust(32, b"\x00")
    payload_offset = hdr_size if len(payload) > 0 else 0
    payload_size = len(payload)
    header = struct.pack(
        "<4sHH32s32sII",
        b"SPK1",
        1,
        flags,
        name_b,
        entry_b,
        payload_offset,
        payload_size,
    )
    with open(out_path, "wb") as f:
        f.write(header)
        if payload_size > 0:
            f.write(payload)

if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else "sample.spk"
    elf_bytes = build_elf64(CODE)
    build_spk(out, "hello_elf", "HELLO.ELF", elf_bytes, flags=1)
    print(f"Wrote {out} with ELF64 payload ({len(elf_bytes)} bytes)")
