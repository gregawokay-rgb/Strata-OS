#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
EVAL_BIN="/tmp/strat_eval_test_$$"
WORK_DIR="/tmp/strat_prim_test_$$"
mkdir -p "$WORK_DIR"
trap 'rm -rf "$EVAL_BIN" "$WORK_DIR"' EXIT

cc -O2 -Wall -Wextra -Wno-unused-parameter "$ROOT_DIR/stratanium/eval.c" -o "$EVAL_BIN"

cat << 'STRAT' > "$WORK_DIR/prims.strat"
fn prim_check(mmio_addr: u64, port16: u16, desc_ptr: u64, page_va: u64, cr3_val: u64, cr0_val: u64, cr4_val: u64, cr8_val: u64, xcr0_val: u64, efer_val: u64, msr_idx: u32, msr_val: u64, leaf: u32, tx_buf: u64, rx_buf: u64, cnt: u64) -> u64 {
    cli();
    let flags: u64 = read_rflags();
    sti();

    swapgs();
    pause();

    mmio_write_u8(mmio_addr, 0x5A);
    let m8: u8 = mmio_read_u8(mmio_addr);
    mmio_write_u16(mmio_addr + 2, 0xBEEF);
    let m16: u16 = mmio_read_u16(mmio_addr + 2);
    mmio_write_u32(mmio_addr + 4, 0x12345678);
    let m32: u32 = mmio_read_u32(mmio_addr + 4);
    mmio_write_u64(mmio_addr + 8, 0x0102030405060708);
    let m64: u64 = mmio_read_u64(mmio_addr + 8);

    port_out_u8(0x3F8, 0x4B);
    let p8: u8 = port_in_u8(0x3F8);
    port_out_u16(port16, 0xCAFE);
    let p16: u16 = port_in_u16(port16);
    port_out_u32(0xCF8, 0x80000010);
    let p32: u32 = port_in_u32(0xCFC);

    outb(0x3F8, 0x55);
    let b2: u8 = inb(0x3F8);
    outw(port16, 0x1234);
    let w2: u16 = inw(port16);
    outl(0xCF8, 0x80000000);
    let l2: u32 = inl(0xCFC);

    outsb(0x3F8, tx_buf, cnt);
    insb(0x3F8, rx_buf, cnt);
    outsw(port16, tx_buf, cnt);
    insw(port16, rx_buf, cnt);
    outsl(port16, tx_buf, cnt);
    insl(port16, rx_buf, cnt);

    let old_cr0: u64 = read_cr0();
    write_cr0(cr0_val);
    let old_cr4: u64 = read_cr4();
    write_cr4(cr4_val);
    let old_cr8: u64 = read_cr8();
    write_cr8(cr8_val);
    let old_xcr0: u64 = read_xcr0();
    write_xcr0(xcr0_val);
    let old_efer: u64 = read_efer();
    write_efer(efer_val);
    write_cr3(cr3_val);
    let cur_cr3: u64 = read_cr3();
    let cr2_addr: u64 = read_cr2();
    invlpg(page_va);

    clflush(page_va);
    clflushopt(page_va + 64);
    wbinvd();

    let t0: u64 = rdtsc();
    let id_val: u64 = cpuid(leaf);
    wrmsr(msr_idx, msr_val);
    let cur_msr: u64 = rdmsr(msr_idx);
    let t1: u64 = rdtsc();

    lgdt(desc_ptr);
    lidt(desc_ptr + 16);

    lfence();
    sfence();
    mfence();

    swapgs();
    hlt();

    return flags ^ old_cr0 ^ old_cr4 ^ old_cr8 ^ old_xcr0 ^ old_efer ^ cur_cr3 ^ cr2_addr ^ id_val ^ cur_msr ^ (t1 - t0) ^ m64 ^ (m8 as u64) ^ (m16 as u64) ^ (m32 as u64) ^ (p8 as u64) ^ (p16 as u64) ^ (p32 as u64) ^ (b2 as u64) ^ (w2 as u64) ^ (l2 as u64);
}
STRAT

"$EVAL_BIN" --emit-c --freestanding "$WORK_DIR/prims.strat" > "$WORK_DIR/prims.c"
asm_count="$(grep -c '__asm__ volatile' "$WORK_DIR/prims.c")"
test "$asm_count" -ge 50

cc -ffreestanding -O2 -Wall -Wextra -c "$WORK_DIR/prims.c" -o "$WORK_DIR/prims.o"
echo "PASS: emitted $asm_count __asm__ volatile blocks and compiled prims.o"
