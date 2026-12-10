// Forward declarations / externs
extern void schedule(void);
extern void outb(unsigned short port, unsigned char val);

struct cpu_regs {
    unsigned long r15, r14, r13, r12, r11, r10, r9, r8;
    unsigned long rbp, rdi, rsi, rdx, rcx, rbx, rax;
    unsigned long int_no, err_code;
    unsigned long rip, cs, eflags, rsp, ss;
};

void timer_handler(void) {
    outb(0x20, 0x20);
    __asm__ __volatile__("sti");
    schedule();
}

void isr_handler(struct cpu_regs *regs) {
    if (regs->int_no == 32) {
        timer_handler();
    } else {
        // Unhandled exception trap: hang safely to inspect via GDB
        __asm__ __volatile__("cli; 1: hlt; jmp 1b");
    }
}
