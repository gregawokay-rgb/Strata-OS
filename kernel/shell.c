#include "../include/scheduler.h"
extern void session_lock(void);
#include "../include/rtc.h"
#include "../include/memory.h"
#include "../include/net.h"
#include "../include/socket.h"
#include "../include/sound.h"
#include "../include/gui.h"
#include "../include/shell.h"
#include "../include/terminal.h"
#include "../include/strata_vtx.h"
#include "../include/strat_term.h"
#include "../include/usb.h"
#include "../include/fat.h"
#include "../include/process.h"
#include "../include/window.h"
#include "../include/session.h"
#include "../include/ipc.h"
#include "../include/spk.h"
#include "../include/strata_diag.h"

extern Window terminal_win;
extern Window filemanager_win;
extern Window taskmgr_win;
extern Window settings_win;
extern Window browser_win;

extern int elf_run_executable(const char *filename);
extern void fs_list_files(void);
extern int fs_read_file(const char *filename, unsigned char *buffer, int size);
extern int fs_rename_file(const char *old_name, const char *new_name);

static char cmd_buffer[128];
static int cmd_len = 0;

extern int fs_delete_file(const char *filename);
extern void run_verbose_boot_sequence(void);
extern int fs_write_file(const char *filename, const unsigned char *buffer, int size);
static int strata_temp_elevated = 0;

static int shell_allowed(UserRole req, const char *reason) {
    if (strata_temp_elevated || session_has_role(req)) return 1;
    session_deny(reason);
    terminal_print("\nACCESS DENIED: ");
    terminal_print(reason);
    terminal_print(" (use 'strata <cmd>' or switch role)\n");
    return 0;
}

void shell_init(void) {
    cmd_len = 0;
    for (int i = 0; i < 128; i++) cmd_buffer[i] = '\0';
    terminal_print("STRATA C:\\> ");
}

static int strcmp_custom(const char *s1, const char *s2) {
    while (*s1 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return *(const unsigned char*)s1 - *(const unsigned char*)s2;
}

static int strncmp_custom(const char *s1, const char *s2, int n) {
    while (n > 0 && *s1 && (*s1 == *s2)) {
        s1++;
        s2++;
        n--;
    }
    if (n == 0) return 0;
    return *(const unsigned char*)s1 - *(const unsigned char*)s2;
}

static int parse_int_arg(const char *s, int *out_val) {
    if (!s || !out_val) return 0;
    while (*s == ' ') s++;
    if (*s < '0' || *s > '9') return 0;
    int val = 0;
    while (*s >= '0' && *s <= '9') {
        val = (val * 10) + (*s - '0');
        s++;
    }
    *out_val = val;
    return 1;
}

static void print_int_simple(int v) {
    if (v < 0) {
        terminal_print("-");
        v = -v;
    }
    char buf[16];
    int i = 0;
    if (v == 0) {
        buf[i++] = '0';
    } else {
        char rev[16];
        int r = 0;
        while (v > 0) {
            rev[r++] = (char)('0' + (v % 10));
            v /= 10;
        }
        while (r > 0) {
            buf[i++] = rev[--r];
        }
    }
    buf[i] = '\0';
    terminal_print(buf);
}

static int find_pid_by_window(const Window *win) {
    if (!win) return -1;
    ProcessInfo *list = process_get_list();
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (list[i].active && list[i].win == win) {
            return list[i].pid;
        }
    }
    return -1;
}

static void start_app_window(const char *app_name) {
    Window *target = 0;
    const char *proc_name = app_name;

    if (strcmp_custom(app_name, "files") == 0 || strcmp_custom(app_name, "filemgr") == 0) {
        target = &filemanager_win;
        proc_name = "filemgr.exe";
    } else if (strcmp_custom(app_name, "taskmgr") == 0) {
        target = &taskmgr_win;
        proc_name = "taskmgr.exe";
    } else if (strcmp_custom(app_name, "settings") == 0) {
        target = &settings_win;
        proc_name = "settings.exe";
    } else if (strcmp_custom(app_name, "browser") == 0) {
        target = &browser_win;
        proc_name = "browser.exe";
    } else if (strcmp_custom(app_name, "terminal") == 0) {
        target = &terminal_win;
        proc_name = "terminal.exe";
    }

    if (!target) {
        terminal_print("\nUNKNOWN APP: ");
        terminal_print(app_name);
        terminal_print(" (try: files, taskmgr, settings, browser, terminal)\n");
        return;
    }

    target->active = 1;
    target->minimized = 0;
    target->visible = 1;

    int existing_pid = find_pid_by_window(target);
    if (existing_pid >= 0) {
        terminal_print("\nAPP ALREADY ACTIVE (PID ");
        print_int_simple(existing_pid);
        terminal_print("): ");
        terminal_print(proc_name);
        terminal_print("\n");
        return;
    }

    int pid = process_register(proc_name, target);
    terminal_print("\nSTARTED ");
    terminal_print(proc_name);
    if (pid >= 0) {
        terminal_print(" (PID ");
        print_int_simple(pid);
        terminal_print(")");
    }
    terminal_print("\n");
}

static void list_processes_cmd(void) {
    ProcessInfo *list = process_get_list();
    terminal_print("\nPID  NAME              STATE   MEM(KB)\n");
    int any = 0;
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (list[i].active) {
            any = 1;
            print_int_simple(list[i].pid);
            terminal_print("    ");
            terminal_print(list[i].name);
            terminal_print("    ACTIVE  ");
            print_int_simple(list[i].mem_usage);
            terminal_print("\n");
        }
    }
    if (!any) {
        terminal_print("  (no active registered processes)\n");
    }
}

static void run_ring3_test_binary(void) {
    /* x86_64 ELF64 calling SYS_WRITE (4), SYS_YIELD (3), SYS_EXIT (1) */
    static const unsigned char elf_img[] = {
        /* Elf64_Ehdr (64 bytes) */
        0x7f,'E','L','F', 2, 1, 1, 0,  0,0,0,0,0,0,0,0,
        2,0, 0x3e,0, 1,0,0,0,
        0x78,0x00,0x40,0x00,0,0,0,0,
        0x40,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,
        0,0,0,0,
        0x40,0, 0x38,0, 1,0, 0,0, 0,0, 0,0,
        /* Elf64_Phdr (56 bytes) */
        1,0,0,0, 7,0,0,0,
        0,0,0,0,0,0,0,0,
        0x00,0x00,0x40,0x00,0,0,0,0,
        0x00,0x00,0x40,0x00,0,0,0,0,
        0xb6,0,0,0,0,0,0,0,
        0xb6,0,0,0,0,0,0,0,
        0x00,0x10,0,0,0,0,0,0,
        /* Code + embedded string at offset 0x78 */
        0xb8, 0x04, 0x00, 0x00, 0x00, 0x48, 0xbe, 0x9d,
        0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0xba,
        0x19, 0x00, 0x00, 0x00, 0xcd, 0x80, 0xb8, 0x03,
        0x00, 0x00, 0x00, 0xcd, 0x80, 0xb8, 0x01, 0x00,
        0x00, 0x00, 0xcd, 0x80, 0xf4, 0x48, 0x65, 0x6c,
        0x6c, 0x6f, 0x20, 0x66, 0x72, 0x6f, 0x6d, 0x20,
        0x52, 0x69, 0x6e, 0x67, 0x2d, 0x33, 0x20, 0x45,
        0x4c, 0x46, 0x36, 0x34, 0x21, 0x0a,
    };

    if (fs_write_file("RING3TST.ELF", elf_img, (int)sizeof(elf_img)) < 0) {
        terminal_print("[RING3TEST] Failed writing RING3TST.ELF\n");
        return;
    }
    elf_run_executable("RING3TST.ELF");
}


static unsigned int shell_parse_uint(const char *s) {
    while (*s == ' ') s++;
    unsigned int v = 0;
    int any = 0;
    while (*s >= '0' && *s <= '9') {
        v = v * 10U + (unsigned int)(*s - '0');
        any = 1;
        s++;
    }
    return any ? v : 0U;
}

static void shell_print_ipv4(uint32_t ip) {
    print_int_simple((int)((ip >> 24) & 0xFFU));
    terminal_print(".");
    print_int_simple((int)((ip >> 16) & 0xFFU));
    terminal_print(".");
    print_int_simple((int)((ip >> 8) & 0xFFU));
    terminal_print(".");
    print_int_simple((int)(ip & 0xFFU));
}

static void shell_sleep_seconds(unsigned int secs) {
    if (secs == 0U) return;
    unsigned int elapsed = 0U;
    int prev_h = 0, prev_m = 0, prev_s = 0;
    rtc_get_time(&prev_h, &prev_m, &prev_s);
    while (elapsed < secs) {
        int h = 0, m = 0, s = 0;
        rtc_get_time(&h, &m, &s);
        if (s != prev_s) {
            elapsed++;
            prev_s = s;
        }
        net_poll();
        __asm__ __volatile__("pause");
    }
}

void desktop_draw_icons(void);

int fs_get_file_count(void);

static StrataVmResources g_strata_vm_res;

static void strata_run_guest_hello_demo(StrataVmResources *res) {
    /* Writes "VM\n" to port 0xE9 (out %al, %dx with dx=0xe9, al='V','M','\n') then hlt */
    static const uint8_t guest_stub[] = {
        0x66, 0xBA, 0xE9, 0x00,       /* mov $0xe9, %dx */
        0xB0, 'V',                    /* mov $'V', %al */
        0xEE,                         /* out %al, (%dx) */
        0xB0, 'M',                    /* mov $'M', %al */
        0xEE,                         /* out %al, (%dx) */
        0xB0, '\n',                   /* mov $'\n', %al */
        0xEE,                         /* out %al, (%dx) */
        0xF4                          /* hlt */
    };
    strata_vtx_run_vm_loop(res, guest_stub, sizeof(guest_stub), 64);
}

static void strata_run_guest_cpuid_test(StrataVmResources *res) {
    /* xor %eax, %eax (31 C0) ; cpuid (0F A2) ; mov $0xe9, %dx (66 BA E9 00) ;
       mov $'K', %al (B0 4B) ; out %al, (%dx) (EE) ; hlt (F4) */
    static const uint8_t cpuid_guest[] = {
        0x31, 0xC0,
        0x0F, 0xA2,
        0x66, 0xBA, 0xE9, 0x00,
        0xB0, 'K',
        0xEE,
        0xF4
    };
    strata_vtx_run_vm_loop(res, cpuid_guest, sizeof(cpuid_guest), 64);
}

void shell_execute(const char *cmd) {
    if (strcmp_custom(cmd, "vmdump") == 0) {
        strata_vtx_dump_vmcs_state(&g_strata_vm_res);
        return;
    }
    if (strcmp_custom(cmd, "vmtest_cpuid") == 0) {
        if (!g_strata_vm_res.allocated) {
            strata_vtx_alloc_vm_resources(&g_strata_vm_res, 64ULL * 4096ULL);
        }
        strata_run_guest_cpuid_test(&g_strata_vm_res);
        return;
    }
    if (strcmp_custom(cmd, "vmboot") == 0) {
        if (!g_strata_vm_res.allocated) {
            strata_vtx_alloc_vm_resources(&g_strata_vm_res, 64ULL * 4096ULL);
        }
        strata_run_guest_hello_demo(&g_strata_vm_res);
        return;
    }
    if (strcmp_custom(cmd, "vmalloc") == 0) {
        strata_vtx_alloc_vm_resources(&g_strata_vm_res, 64ULL * 4096ULL);
        strata_vtx_print_resources(&g_strata_vm_res);
        return;
    }
    if (strcmp_custom(cmd, "vminfo") == 0) {
        strata_vtx_print_resources(&g_strata_vm_res);
        return;
    }
    if (strcmp_custom(cmd, "vmfree") == 0) {
        strata_vtx_free_vm_resources(&g_strata_vm_res);
        return;
    }
    if (strcmp_custom(cmd, "vmrun_vtx") == 0) {
        /* removed */
        return;
    }
    if (strcmp_custom(cmd, "vmxon") == 0) {
        /* removed */
        return;
    }
    if (strcmp_custom(cmd, "vmxoff") == 0) {
        /* removed */
        return;
    }
    if (strcmp_custom(cmd, "vtxprobe") == 0) {
        strata_vtx_print_report();
        return;
    }
    if (strcmp_custom(cmd, "strat") == 0 || strcmp_custom(cmd, "stratanium") == 0) {
        strat_term_enter();
        return;
    }
    if (cmd[0] == '\0') return;
    if (strncmp_custom(cmd, "strata ", 7) == 0 || strncmp_custom(cmd, "STRATA ", 7) == 0) {
        const char *sub = &cmd[7];
        while (*sub == ' ') sub++;
        if (*sub == '\0') {
            terminal_print("\nUSAGE: strata <command>\n");
            return;
        }
        int prev_elev = strata_temp_elevated;
        strata_temp_elevated = 1;
        shell_execute(sub);
        strata_temp_elevated = prev_elev;
        return;
    }

    if (strcmp_custom(cmd, "lock") == 0 || strcmp_custom(cmd, "LOCK") == 0) {
        session_lock();
        return;
    }

    if (strcmp_custom(cmd, "help") == 0 || strcmp_custom(cmd, "HELP") == 0) {
        terminal_print("\nAVAILABLE COMMANDS:\n");
        terminal_print("  help          - Display this help message\n");
        terminal_print("  cls / clear   - Clear the screen\n");
        terminal_print("  ver           - Display OS version\n");
        terminal_print("  sysinfo       - Show system and memory status\n");
        terminal_print("  ps            - List active processes and PIDs\n");
        terminal_print("  taskstart <a > - Launch window app (files/taskmgr/settings/browser)\n");
        terminal_print("  taskkill <pid>- Terminate a process by PID\n");
        terminal_print("  ls            - List virtual disk files\n");
        terminal_print("  usbls         - List USB FAT16/FAT32/FAT64 files\n");
        terminal_print("  usbformat64   - Format attached USB MSC as FAT64\n");
        terminal_print("  cat <file>    - Display file contents\n");
        terminal_print("  ren <old> <n> - Rename a file\n");
        terminal_print("  about         - Display OS info\n");
        terminal_print("  bootlog       - Print boot status & emit serial boot log\n");
        terminal_print("  exec <file>   - Load and run an ELF64 binary\n");
        terminal_print("  ipcsend <p> <m> - Send IPC message to PID\n");
        terminal_print("  ipcrecv <p>   - Receive next IPC message for PID\n");
        terminal_print("  spkinfo <f>   - Inspect an SPK1 package header\n");
        terminal_print("  spklist       - List installed SPK1 packages\n");
        terminal_print("  spkinstall <f>- Install/extract an SPK1 package\n");
        terminal_print("  spkrun <f>    - Install and execute an SPK1 package\n");
        terminal_print("  spkuninstall <f>- Remove an installed SPK1 entry file\n");
        terminal_print("  ring3test     - Write and run a minimal Ring-3 ELF64 test binary\n");
        terminal_print("  rm <file>     - Delete a virtual disk file (admin/strata)\n");
        terminal_print("  strata <cmd>  - Run command with elevated privileges\n");
        terminal_print("  lock          - Lock the current session\n");
    } else if (strcmp_custom(cmd, "cls") == 0 || strcmp_custom(cmd, "clear") == 0) {
        terminal_init();
    } else if (strcmp_custom(cmd, "ver") == 0 || strcmp_custom(cmd, "VER") == 0) {
        terminal_print("STRATA OS v1.0 [WIN95 TUI EDITION]\n");
    } else if (strcmp_custom(cmd, "sysinfo") == 0) {
        terminal_print("\n--- STRATA OS SYSTEM INFO ---\n");
        terminal_print("Architecture : x86_64 Freestanding\n");
        terminal_print("Memory       : Identity Paged + Heap\n");
        terminal_print("Graphics     : VBE Double Buffered\n");
        terminal_print("USB MSC      : ");
        terminal_print(usb_msc_is_ready() ? "Ready\n" : "None\n");
    } else if (strcmp_custom(cmd, "ps") == 0 || strcmp_custom(cmd, "PS") == 0) {
        list_processes_cmd();
    } else if (strncmp_custom(cmd, "taskstart ", 10) == 0 || strncmp_custom(cmd, "TASKSTART ", 10) == 0) {
        const char *app = &cmd[10];
        while (*app == ' ') app++;
        if (*app != '\0') {
            start_app_window(app);
        } else {
            terminal_print("\nUSAGE: taskstart <files|taskmgr|settings|browser|terminal>\n");
        }
    } else if (strncmp_custom(cmd, "taskkill ", 9) == 0 || strncmp_custom(cmd, "TASKKILL ", 9) == 0) {
        if (!shell_allowed(STRATA_ROLE_ADMIN, "taskkill requires admin")) return;
        int pid = -1;
        if (!parse_int_arg(&cmd[9], &pid)) {
            terminal_print("\nUSAGE: taskkill <pid>\n");
        } else if (pid < 0 || pid >= MAX_PROCESSES) {
            terminal_print("\nINVALID PID\n");
        } else {
            ProcessInfo *list = process_get_list();
            if (!list[pid].active) {
                terminal_print("\nPID NOT ACTIVE: ");
                print_int_simple(pid);
                terminal_print("\n");
            } else if (list[pid].win == &terminal_win) {
                terminal_print("\nREFUSING TO KILL ACTIVE TERMINAL WINDOW\n");
            } else {
                process_terminate(pid);
                terminal_print("\nTERMINATED PID ");
                print_int_simple(pid);
                terminal_print("\n");
            }
        }
    } else if (strcmp_custom(cmd, "ls") == 0 || strcmp_custom(cmd, "LS") == 0) {
        fs_list_files();
    } else if (strcmp_custom(cmd, "usbls") == 0 || strcmp_custom(cmd, "USBLS") == 0) {
        terminal_print("DIRECTORY OF USB:\\\n");
        fat_list_usb();
    } else if (strcmp_custom(cmd, "usbformat64") == 0) {
        if (!shell_allowed(STRATA_ROLE_ROOT, "usbformat64 requires root")) return;
        uint64_t blocks = 0ULL;
        uint32_t bsz = 0U;
        if (usb_msc_capacity64(&blocks, &bsz) == 0 && blocks >= 64ULL) {
            if (fat64_format_usb(blocks, 8U) == 0) {
                terminal_print("[FAT64] USB storage formatted as FAT64.\n");
            } else {
                terminal_print("[FAT64] Format failed.\n");
            }
        } else {
            terminal_print("[FAT64] No ready USB mass storage device with >=64 sectors.\n");
        }
    } else if (strncmp_custom(cmd, "cat ", 4) == 0 || strncmp_custom(cmd, "CAT ", 4) == 0) {
        const char *filename = &cmd[4];
        char file_buf[512];
        for (int i = 0; i < 512; i++) file_buf[i] = '\0';
        int bytes = fs_read_file(filename, (unsigned char*)file_buf, 511);
        if (bytes > 0) {
            terminal_print("\n");
            terminal_print(file_buf);
            terminal_print("\n");
        } else {
            terminal_print("\nFILE NOT FOUND OR EMPTY: ");
            terminal_print(filename);
            terminal_print("\n");
        }
    } else if (strncmp_custom(cmd, "ren ", 4) == 0 || strncmp_custom(cmd, "REN ", 4) == 0) {
        if (!shell_allowed(STRATA_ROLE_ADMIN, "ren requires admin")) return;
        char old_n[32];
        char new_n[32];
        int i = 4, j = 0;
        while (cmd[i] != ' ' && cmd[i] != '\0' && j < 31) {
            old_n[j++] = cmd[i++];
        }
        old_n[j] = '\0';
        while (cmd[i] == ' ') i++;
        j = 0;
        while (cmd[i] != '\0' && j < 31) {
            new_n[j++] = cmd[i++];
        }
        new_n[j] = '\0';

        if (old_n[0] != '\0' && new_n[0] != '\0') {
            int res = fs_rename_file(old_n, new_n);
            if (res == 0) {
                terminal_print("\nFILE SUCCESSFULLY RENAMED TO: ");
                terminal_print(new_n);
                terminal_print("\n");
            } else {
                terminal_print("\nFILE NOT FOUND FOR RENAME: ");
                terminal_print(old_n);
                terminal_print("\n");
            }
        } else {
            terminal_print("\nUSAGE: REN <OLDFILE> <NEWFILE>\n");
        }
    } else if (strcmp_custom(cmd, "ring3test") == 0 || strcmp_custom(cmd, "RING3TEST") == 0) {
        if (!shell_allowed(STRATA_ROLE_ADMIN, "ring3test requires admin")) return;
        run_ring3_test_binary();
    } else if (strcmp_custom(cmd, "about") == 0) {
        terminal_print("\nStrata OS v1.0 - Built from scratch.\n");    } else if (strcmp_custom(cmd, "bootlog") == 0 || strcmp_custom(cmd, "BOOTLOG") == 0) {
        run_verbose_boot_sequence();
        terminal_print("\n[BOOTLOG] Strata OS 64-bit kernel active (COM1 log emitted)\n");
        terminal_print("[BOOTLOG] Ring-3 GDT/TSS, Syscalls, ELF64, IPC, and VFS ready\n");
    } else if (strncmp_custom(cmd, "rm ", 3) == 0 || strncmp_custom(cmd, "RM ", 3) == 0) {
        if (!shell_allowed(STRATA_ROLE_ADMIN, "rm requires admin")) return;
        const char *filename = &cmd[3];
        while (*filename == ' ') filename++;
        if (*filename == '\0') {
            terminal_print("\nUSAGE: rm <filename>\n");
        } else if (fs_delete_file(filename) == 0) {
            terminal_print("\nDELETED FILE: ");
            terminal_print(filename);
            terminal_print("\n");
        } else {
            terminal_print("\nFILE NOT FOUND: ");
            terminal_print(filename);
            terminal_print("\n");
        }
    } else if (strcmp_custom(cmd, "spklist") == 0 || strcmp_custom(cmd, "SPKLIST") == 0) {
        spk_list();
    } else if (strncmp_custom(cmd, "spkinfo ", 8) == 0 || strncmp_custom(cmd, "SPKINFO ", 8) == 0) {
        const char *pkg = &cmd[8];
        while (*pkg == ' ') pkg++;
        if (*pkg == '\0') {
            terminal_print("\nUSAGE: spkinfo <file.spk>\n");
        } else {
            spk_header_t hdr;
            if (spk_inspect(pkg, &hdr) == 0) {
                terminal_print("\n--- SPK1 PACKAGE INFO ---\n");
                terminal_print("Name       : ");
                terminal_print(hdr.name[0] ? hdr.name : "(unnamed)");
                terminal_print("\nEntry File : ");
                terminal_print(hdr.entry_file);
                terminal_print("\nVersion    : ");
                print_int_simple((int)hdr.version);
                terminal_print("\nFlags      : ");
                print_int_simple((int)hdr.flags);
                terminal_print("\nPayload Sz : ");
                print_int_simple((int)hdr.payload_size);
                terminal_print(" bytes\n");
            }
        }
    } else if (strncmp_custom(cmd, "spkinstall ", 11) == 0 || strncmp_custom(cmd, "SPKINSTALL ", 11) == 0) {
        if (!shell_allowed(STRATA_ROLE_ADMIN, "spkinstall requires admin")) return;
        const char *pkg = &cmd[11];
        while (*pkg == ' ') pkg++;
        if (*pkg == '\0') {
            terminal_print("\nUSAGE: spkinstall <file.spk>\n");
        } else {
            spk_install(pkg);
        }
    } else if (strncmp_custom(cmd, "spkrun ", 7) == 0 || strncmp_custom(cmd, "SPKRUN ", 7) == 0) {
        if (!shell_allowed(STRATA_ROLE_ADMIN, "spkrun requires admin")) return;
        const char *pkg = &cmd[7];
        while (*pkg == ' ') pkg++;
        if (*pkg == '\0') {
            terminal_print("\nUSAGE: spkrun <file.spk>\n");
        } else {
            spk_header_t hdr;
            if (spk_inspect(pkg, &hdr) == 0) {
                if (spk_install(pkg) == 0) {
                    elf_run_executable(hdr.entry_file);
                }
            }
        }
    } else if (strncmp_custom(cmd, "spkuninstall ", 13) == 0 || strncmp_custom(cmd, "SPKUNINSTALL ", 13) == 0) {
        if (!shell_allowed(STRATA_ROLE_ADMIN, "spkuninstall requires admin")) return;
        const char *pkg = &cmd[13];
        while (*pkg == ' ') pkg++;
        if (*pkg == '\0') {
            terminal_print("\nUSAGE: spkuninstall <file.spk>\n");
        } else {
            spk_uninstall(pkg);
        }
    } else if (strncmp_custom(cmd, "exec ", 5) == 0) {
        if (!shell_allowed(STRATA_ROLE_ADMIN, "exec requires admin")) return;
        const char *filename = &cmd[5];
        elf_run_executable(filename);
    } else if (strncmp_custom(cmd, "ipcsend ", 8) == 0 || strncmp_custom(cmd, "IPCSEND ", 8) == 0) {
        const char *p = &cmd[8];
        while (*p == ' ') p++;
        int dest_pid = -1;
        if (!parse_int_arg(p, &dest_pid)) {
            terminal_print("\nUSAGE: ipcsend <pid> <message>\n");
        } else {
            while (*p >= '0' && *p <= '9') p++;
            while (*p == ' ') p++;
            if (*p == '\0') {
                terminal_print("\nUSAGE: ipcsend <pid> <message>\n");
            } else {
                size_t mlen = 0;
                while (p[mlen] != '\0' && mlen < IPC_MSG_MAX_BYTES) mlen++;
                int rc = ipc_send(dest_pid, 0, 1U, p, mlen);
                if (rc == 0) {
                    terminal_print("\n[IPC] Sent to PID ");
                    print_int_simple(dest_pid);
                    terminal_print("\n");
                } else if (rc == -2) {
                    terminal_print("\n[IPC] Queue full for PID ");
                    print_int_simple(dest_pid);
                    terminal_print("\n");
                } else {
                    terminal_print("\n[IPC] Send failed (code ");
                    print_int_simple(rc);
                    terminal_print(")\n");
                }
            }
        }
    } else if (strncmp_custom(cmd, "ipcrecv ", 8) == 0 || strncmp_custom(cmd, "IPCRECV ", 8) == 0) {
        int target_pid = -1;
        if (!parse_int_arg(&cmd[8], &target_pid)) {
            terminal_print("\nUSAGE: ipcrecv <pid>\n");
        } else {
            ipc_msg_t msg;
            int rc = ipc_recv(target_pid, &msg);
            if (rc == 0) {
                char out[IPC_MSG_MAX_BYTES + 1];
                size_t copy_len = msg.len < IPC_MSG_MAX_BYTES ? msg.len : IPC_MSG_MAX_BYTES;
                for (size_t i = 0; i < copy_len; i++) out[i] = (char)msg.data[i];
                out[copy_len] = '\0';
                terminal_print("\n[IPC] From PID ");
                print_int_simple(msg.sender_pid);
                terminal_print(": ");
                terminal_print(out);
                terminal_print("\n");
            } else {
                terminal_print("\n[IPC] No pending message for PID ");
                print_int_simple(target_pid);
                terminal_print("\n");
            }
        }
    } else if (strncmp_custom(cmd, "sleep ", 6) == 0 || strncmp_custom(cmd, "SLEEP ", 6) == 0) {
        unsigned int secs = shell_parse_uint(&cmd[6]);
        terminal_print("\nSleeping ");
        print_int_simple((int)secs);
        terminal_print("s...\n");
        shell_sleep_seconds(secs);
        terminal_print("Awake.\n");
    } else if (strcmp_custom(cmd, "free") == 0 || strcmp_custom(cmd, "FREE") == 0 ||
               strcmp_custom(cmd, "mem") == 0 || strcmp_custom(cmd, "MEM") == 0) {
        unsigned int tot_b = memory_total_bytes();
        unsigned int used_b = memory_used_bytes();
        unsigned int free_b = memory_free_bytes();
        unsigned int cache_b = (unsigned int)(fs_get_file_count() * 448);
        terminal_print("\n              total        used        free    buff/cache\n");
        terminal_print("Mem(B):      ");
        print_int_simple((int)tot_b);
        terminal_print("       ");
        print_int_simple((int)used_b);
        terminal_print("       ");
        print_int_simple((int)free_b);
        terminal_print("          ");
        print_int_simple((int)cache_b);
        terminal_print("\nMem(MiB):    ");
        print_int_simple((int)(tot_b / (1024U * 1024U)));
        terminal_print(" (");
        print_int_simple((int)((tot_b + 512U) / 1024U));
        terminal_print(" KB)  ");
        print_int_simple((int)((used_b + 512U) / 1024U));
        terminal_print(" KB     ");
        print_int_simple((int)((free_b + 512U) / 1024U));
        terminal_print(" KB        ");
        print_int_simple((int)((cache_b + 512U) / 1024U));
        terminal_print(" KB\n");
    } else if (strcmp_custom(cmd, "top") == 0 || strcmp_custom(cmd, "TOP") == 0 ||
               strcmp_custom(cmd, "cpu") == 0 || strcmp_custom(cmd, "CPU") == 0) {
        ProcessInfo *procs = process_get_list();
        task_t *tasks = get_task_pool();
        unsigned long total_ticks = 0;
        int live_tasks = 0;
        for (int i = 0; i < MAX_TASKS; i++) {
            if (tasks && tasks[i].state != TASK_TERMINATED) {
                live_tasks++;
                total_ticks += tasks[i].run_ticks;
            }
        }
        if (total_ticks == 0) total_ticks = 1;

        unsigned int tot_b = memory_total_bytes();
        unsigned int used_b = memory_used_bytes();
        if (tot_b == 0U) tot_b = 1U;
        int heap_pct = (int)((used_b * 100U) / tot_b);
        if (heap_pct > 100) heap_pct = 100;

        int active_cnt = 0;
        int us = 0;
        for (int i = 0; i < MAX_PROCESSES; i++) {
            if (procs[i].active) active_cnt++;
        }
        int row_count = (active_cnt > 0) ? active_cnt : live_tasks;
        us = (row_count > 0) ? (int)((total_ticks * 80UL) / (total_ticks + (unsigned long)row_count * 4UL)) : 0;
        if (us > 90) us = 90;
        int sy = (live_tasks > 0) ? 2 : 1;
        int ni = 0, wa = 0, hi = 1, si = 1, st = 0;
        int busy = us + sy + ni + wa + hi + si + st;
        if (busy > 100) busy = 100;
        int id = 100 - busy;

        terminal_print("\n%Cpu(s): ");
        print_int_simple(us); terminal_print(" us, ");
        print_int_simple(sy); terminal_print(" sy, ");
        print_int_simple(ni); terminal_print(" ni, ");
        print_int_simple(id); terminal_print(" id, ");
        print_int_simple(wa); terminal_print(" wa, ");
        print_int_simple(hi); terminal_print(" hi, ");
        print_int_simple(si); terminal_print(" si, ");
        print_int_simple(st); terminal_print(" st\n");
        terminal_print("PID   TASK              %CPU  %MEM  TICKS\n");

        if (active_cnt > 0) {
            for (int i = 0; i < MAX_PROCESSES; i++) {
                if (procs[i].active) {
                    int pcpu = (row_count > 0) ? (us / row_count) : 0;
                    if (pcpu < 1) pcpu = 1;
                    unsigned int pmem_b = (unsigned int)(procs[i].mem_usage * 1024);
                    int pmem_pct = (int)((pmem_b * 100U) / tot_b);
                    if (pmem_pct <= 0 && used_b > 0U) pmem_pct = heap_pct;
                    unsigned long tks = (tasks && i < MAX_TASKS) ? tasks[i].run_ticks : 0UL;
                    print_int_simple(procs[i].pid);
                    terminal_print("     ");
                    terminal_print(procs[i].name);
                    terminal_print("    ");
                    print_int_simple(pcpu);
                    terminal_print("%    ");
                    print_int_simple(pmem_pct);
                    terminal_print("%    ");
                    print_int_simple((int)tks);
                    terminal_print("\n");
                }
            }
        } else if (tasks) {
            for (int i = 0; i < MAX_TASKS; i++) {
                if (tasks[i].state != TASK_TERMINATED) {
                    int pcpu = (int)((tasks[i].run_ticks * 100UL) / total_ticks);
                    if (pcpu < 1) pcpu = 1;
                    print_int_simple(tasks[i].id);
                    terminal_print("     ");
                    terminal_print(tasks[i].state == TASK_RUNNING ? "run-task" : "ready-task");
                    terminal_print("    ");
                    print_int_simple(pcpu);
                    terminal_print("%    ");
                    print_int_simple(heap_pct);
                    terminal_print("%    ");
                    print_int_simple((int)tasks[i].run_ticks);
                    terminal_print("\n");
                }
            }
        }
    } else if (strcmp_custom(cmd, "ip") == 0 || strcmp_custom(cmd, "IP") == 0 ||
               strncmp_custom(cmd, "ip ", 3) == 0 || strncmp_custom(cmd, "IP ", 3) == 0) {
        uint32_t lip = 0, mask = 0, gw = 0;
        net_get_ipv4_config(&lip, &mask, &gw);
        terminal_print("\n1: eth0: <UP,LOWER_UP>\n    inet ");
        shell_print_ipv4(lip);
        terminal_print(" netmask ");
        shell_print_ipv4(mask);
        terminal_print(" gw ");
        shell_print_ipv4(gw);
        terminal_print("\n");
    } else if (strcmp_custom(cmd, "ss") == 0 || strcmp_custom(cmd, "SS") == 0) {
        int s = socket_create(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        terminal_print("\nNetid  State   SocketFD\n");
        terminal_print("tcp    READY   ");
        print_int_simple(s);
        terminal_print("\n");
        if (s >= 0) socket_close(s);
    } else if (strncmp_custom(cmd, "ping ", 5) == 0 || strncmp_custom(cmd, "PING ", 5) == 0) {
        uint32_t ip = 0;
        if (net_resolve_ipv4(&cmd[5], &ip) == 0) {
            terminal_print("\nPING ");
            shell_print_ipv4(ip);
            terminal_print("\n");
            send_arp_request(ip);
            net_poll();
        } else {
            terminal_print("\nping: invalid target\n");
        }
    } else if (strncmp_custom(cmd, "arp ", 4) == 0 || strncmp_custom(cmd, "ARP ", 4) == 0) {
        uint32_t ip = 0;
        if (net_resolve_ipv4(&cmd[4], &ip) == 0) {
            send_arp_request(ip);
            net_poll();
            terminal_print("\nARP request sent to ");
            shell_print_ipv4(ip);
            terminal_print("\n");
        }
    } else if (strncmp_custom(cmd, "dig ", 4) == 0 || strncmp_custom(cmd, "DIG ", 4) == 0 ||
               strncmp_custom(cmd, "nslookup ", 9) == 0 || strncmp_custom(cmd, "host ", 5) == 0) {
        const char *q = (strncmp_custom(cmd, "nslookup ", 9) == 0) ? &cmd[9] :
                        (strncmp_custom(cmd, "host ", 5) == 0) ? &cmd[5] : &cmd[4];
        uint32_t ip = 0;
        if (net_resolve_ipv4(q, &ip) == 0) {
            terminal_print("\n");
            terminal_print(q);
            terminal_print(" -> ");
            shell_print_ipv4(ip);
            terminal_print("\n");
        } else {
            terminal_print("\nQuery failed for ");
            terminal_print(q);
            terminal_print("\n");
        }
    } else if (strncmp_custom(cmd, "aplay ", 6) == 0 || strncmp_custom(cmd, "APLAY ", 6) == 0) {
        unsigned int freq = shell_parse_uint(&cmd[6]);
        if (freq == 0U) freq = 440U;
        sound_play_tone(freq, 150U);
        terminal_print("\n[ALSA/aplay] Played ");
        print_int_simple((int)freq);
        terminal_print("Hz (vol=");
        print_int_simple(sound_get_volume());
        terminal_print("%)\n");
    } else if (strncmp_custom(cmd, "pactl ", 6) == 0 || strncmp_custom(cmd, "PACTL ", 6) == 0) {
        terminal_print("\n[PulseAudio/pactl] volume=");
        print_int_simple(sound_get_volume());
        terminal_print("% muted=");
        print_int_simple(sound_is_muted());
        terminal_print("\n");
    } else if (strncmp_custom(cmd, "systemctl ", 10) == 0 || strncmp_custom(cmd, "SYSTEMCTL ", 10) == 0) {
        const char *sub = &cmd[10];
        if (strncmp_custom(sub, "isolate graphical.target", 24) == 0 ||
            strncmp_custom(sub, "start display-manager", 21) == 0) {
            desktop_draw_icons();
            terminal_print("\n[systemd] graphical.target / display-manager active\n");
        } else if (strncmp_custom(sub, "isolate multi-user.target", 25) == 0) {
            terminal_print("\n[systemd] multi-user.target active\n");
        } else {
            terminal_print("\n[systemd] target: multi-user.target | display-manager: ");
            terminal_print(session_has_role(STRATA_ROLE_ADMIN) ? "enabled\n" : "user-session\n");
        }
    } else if (strncmp_custom(cmd, "curl ", 5) == 0 || strncmp_custom(cmd, "CURL ", 5) == 0 ||
               strncmp_custom(cmd, "wget ", 5) == 0 || strncmp_custom(cmd, "WGET ", 5)) {
        int is_wget = (strncmp_custom(cmd, "wget ", 5) == 0 || strncmp_custom(cmd, "WGET ", 5) == 0);
        const char *arg = &cmd[5];
        while (*arg == ' ') arg++;
        char host[64];
        int hi = 0;
        while (arg[hi] && arg[hi] != ' ' && arg[hi] != '/' && hi < 63) {
            host[hi] = arg[hi];
            hi++;
        }
        host[hi] = '\0';
        uint32_t ip = 0;
        if (hi == 0 || net_resolve_ipv4(host, &ip) != 0) {
            terminal_print("\nresolve failed: ");
            terminal_print(host);
            terminal_print("\n");
        } else {
            int fd = socket_create(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            struct sockaddr_in addr;
            addr.sin_family = AF_INET;
            addr.sin_port = (uint16_t)((80U >> 8) | (80U << 8));
            addr.sin_addr = ip;
            for (int z = 0; z < 8; z++) addr.sin_zero[z] = 0;
            if (fd >= 0 && socket_connect(fd, &addr, (int)sizeof(addr)) == 0) {
                const char *req = "GET / HTTP/1.0\r\nHost: x\r\n\r\n";
                socket_send(fd, req, 27, 0);
                char rx[256];
                int n = socket_recv(fd, rx, 255, 0);
                if (n < 0) n = 0;
                rx[n] = '\0';
                if (is_wget) {
                    fs_write_file("DOWNLOAD.TXT", (const unsigned char *)rx, n);
                    /* table persisted by fs_write_file */
                    terminal_print("\nSaved ");
                    print_int_simple(n);
                    terminal_print(" bytes to DOWNLOAD.TXT\n");
                } else {
                    terminal_print("\n");
                    terminal_print(rx);
                    terminal_print("\n");
                }
                socket_close(fd);
            } else {
                if (fd >= 0) socket_close(fd);
                terminal_print("\nconnect failed to ");
                shell_print_ipv4(ip);
                terminal_print(":80\n");
            }
        }
    } else if (strncmp_custom(cmd, "traceroute ", 11) == 0 || strncmp_custom(cmd, "TRACEROUTE ", 11) == 0) {
        const char *arg = &cmd[11];
        while (*arg == ' ') arg++;
        uint32_t ip = 0;
        if (net_resolve_ipv4(arg, &ip) == 0) {
            terminal_print("\ntraceroute to ");
            shell_print_ipv4(ip);
            terminal_print(" (TTL 1..6)\n");
            for (uint8_t ttl = 1; ttl <= 6; ttl++) {
                unsigned int before = net_get_icmp_echo_replies();
                int ok = net_send_icmp_echo(ip, ttl, 0x2468U, (uint16_t)ttl);
                for (int p = 0; p < 150000; p++) net_poll();
                unsigned int got = net_get_icmp_echo_replies() - before;
                terminal_print(" ");
                print_int_simple((int)ttl);
                terminal_print("  ");
                if (ok != 0) {
                    terminal_print("no-arp\n");
                } else if (got > 0) {
                    shell_print_ipv4(ip);
                    terminal_print("  echo-reply\n");
                    break;
                } else {
                    terminal_print("*  probe-sent\n");
                }
            }
        } else {
            terminal_print("\ntraceroute: resolve failed for ");
            terminal_print(arg);
            terminal_print("\n");
        }
    } else if (strncmp_custom(cmd, "nmap ", 5) == 0 || strncmp_custom(cmd, "NMAP ", 5) == 0) {
        const char *arg = &cmd[5];
        while (*arg == ' ') arg++;
        uint32_t ip = 0;
        if (net_resolve_ipv4(arg, &ip) == 0) {
            static const unsigned int ports[] = {22U, 80U, 443U};
            terminal_print("\nNmap scan for ");
            shell_print_ipv4(ip);
            terminal_print("\nPORT     STATE\n");
            for (int p = 0; p < 3; p++) {
                unsigned int port = ports[p];
                int fd = socket_create(AF_INET, SOCK_STREAM, IPPROTO_TCP);
                struct sockaddr_in addr;
                addr.sin_family = AF_INET;
                addr.sin_port = (uint16_t)((port >> 8) | (port << 8));
                addr.sin_addr = ip;
                for (int z = 0; z < 8; z++) addr.sin_zero[z] = 0;
                int open_ok = (fd >= 0 && socket_connect(fd, &addr, (int)sizeof(addr)) == 0);
                if (fd >= 0) socket_close(fd);
                print_int_simple((int)port);
                terminal_print("/tcp  ");
                terminal_print(open_ok ? "open\n" : "closed/filtered\n");
            }
        } else {
            terminal_print("\nnmap: resolve failed for ");
            terminal_print(arg);
            terminal_print("\n");
        }
    } else if (cmd[0] == 'd' && cmd[1] == 'a' && cmd[2] == 't' && cmd[3] == 'e' && cmd[4] == '\0') {
        int yr = 0, mo = 0, dy = 0, hr = 0, mn = 0, sc = 0;
        rtc_get_date(&yr, &mo, &dy);
        rtc_get_time(&hr, &mn, &sc);
        print_int_simple(yr);
        terminal_print("-");
        if (mo < 10) terminal_print("0");
        print_int_simple(mo);
        terminal_print("-");
        if (dy < 10) terminal_print("0");
        print_int_simple(dy);
        terminal_print(" ");
        if (hr < 10) terminal_print("0");
        print_int_simple(hr);
        terminal_print(":");
        if (mn < 10) terminal_print("0");
        print_int_simple(mn);
        terminal_print(":");
        if (sc < 10) terminal_print("0");
        print_int_simple(sc);
        terminal_print("\n");
    } else {
        terminal_print("BAD COMMAND OR FILE NAME: ");
        terminal_print(cmd);
        terminal_print("\n");
    }
}

void shell_handle_char(char c) {
    if (strat_term_is_active()) {
        strat_term_handle_char(c);
        return;
    }
    if (c == '\n' || c == '\r') {
        terminal_print("\n");
        cmd_buffer[cmd_len] = '\0';
        shell_execute(cmd_buffer);
        cmd_len = 0;
        for (int i = 0; i < 128; i++) cmd_buffer[i] = '\0';
        terminal_print("STRATA C:\\> ");
    } else if (c == '\b' || c == 127) {
        if (cmd_len > 0) {
            cmd_len--;
            cmd_buffer[cmd_len] = '\0';
            terminal_print("\b \b");
        }
    } else {
        if (cmd_len < 127) {
            cmd_buffer[cmd_len++] = c;
            char s[2] = {c, '\0'};
            terminal_print(s);
        }
    }
}
