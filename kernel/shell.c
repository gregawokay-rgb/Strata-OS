#include "../include/shell.h"
#include "../include/terminal.h"
#include "../include/usb.h"
#include "../include/fat.h"
#include "../include/process.h"
#include "../include/window.h"

extern Window terminal_win;
extern Window filemanager_win;
extern Window taskmgr_win;
extern Window settings_win;
extern Window browser_win;

extern int elf_load_executable(const char *filename);
extern void fs_list_files(void);
extern int fs_read_file(const char *filename, unsigned char *buffer, int size);
extern int fs_rename_file(const char *old_name, const char *new_name);

static char cmd_buffer[128];
static int cmd_len = 0;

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

static void shell_execute(const char *cmd) {
    if (cmd[0] == '\0') return;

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
        terminal_print("  exec <file>   - Execute an ELF binary\n");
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
    } else if (strcmp_custom(cmd, "about") == 0) {
        terminal_print("\nStrata OS v1.0 - Built from scratch.\n");
    } else if (strncmp_custom(cmd, "exec ", 5) == 0) {
        const char *filename = &cmd[5];
        elf_load_executable(filename);
    } else {
        terminal_print("BAD COMMAND OR FILE NAME: ");
        terminal_print(cmd);
        terminal_print("\n");
    }
}

void shell_handle_char(char c) {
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
