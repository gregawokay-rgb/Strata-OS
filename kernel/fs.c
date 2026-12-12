#include "../include/terminal.h"
#include "../include/session.h"

extern void disk_read_sector(unsigned int lba, unsigned char *buffer);
extern void disk_read_sectors(unsigned int start_lba, unsigned char *buffer, int sector_count);
extern void disk_write_sector(unsigned int lba, const unsigned char *buffer);

#define MAX_FILES 16
#define NAME_LEN 32
#define MAX_FILE_SIZE 448
#define FS_START_LBA 10

typedef struct {
    char name[NAME_LEN];
    char data[MAX_FILE_SIZE];
    int size;
    int used;
} FileEntry;

static FileEntry file_table[MAX_FILES];

static int fs_sector_count(void) {
    int bytes = (int)sizeof(file_table);
    return (bytes + 511) / 512;
}

static void fs_flush_table(void) {
    int sectors = fs_sector_count();
    const unsigned char *raw = (const unsigned char *)file_table;
    for (int s = 0; s < sectors; s++) {
        unsigned char blk[512];
        int total_bytes = (int)sizeof(file_table);
        int offset = s * 512;
        for (int b = 0; b < 512; b++) {
            blk[b] = (offset + b < total_bytes) ? raw[offset + b] : 0;
        }
        disk_write_sector((unsigned int)(FS_START_LBA + s), blk);
    }
}

void fs_init(void) {
    unsigned char first_sector[512];
    disk_read_sector(FS_START_LBA, first_sector);

    FileEntry *first_entry = (FileEntry *)first_sector;

    int is_blank = 1;
    for (int i = 0; i < 512; i++) {
        if (first_sector[i] != 0) {
            is_blank = 0;
            break;
        }
    }

    if (is_blank || (first_entry[0].used != 1 && first_entry[0].used != 0)) {
        for (int i = 0; i < MAX_FILES; i++) {
            file_table[i].used = 0;
            file_table[i].size = 0;
            for (int j = 0; j < NAME_LEN; j++) file_table[i].name[j] = '\0';
            for (int j = 0; j < MAX_FILE_SIZE; j++) file_table[i].data[j] = '\0';
        }

        const char *f1_name = "README.TXT";
        for (int j = 0; f1_name[j] != '\0'; j++) file_table[0].name[j] = f1_name[j];
        const char *f1_text = "Welcome to Strata OS Persistent Filesystem!\n";
        int f1_len = 0;
        while (f1_text[f1_len] != '\0') {
            file_table[0].data[f1_len] = f1_text[f1_len];
            f1_len++;
        }
        file_table[0].size = f1_len;
        file_table[0].used = 1;

        const char *f2_name = "NOTES.TXT";
        for (int j = 0; f2_name[j] != '\0'; j++) file_table[1].name[j] = f2_name[j];
        const char *f2_text = "Strata OS is fully dynamic and real!\n";
        int f2_len = 0;
        while (f2_text[f2_len] != '\0') {
            file_table[1].data[f2_len] = f2_text[f2_len];
            f2_len++;
        }
        file_table[1].size = f2_len;
        file_table[1].used = 1;

        fs_flush_table();
    } else {
        int sectors = fs_sector_count();
        unsigned char *load_buf = (unsigned char *)file_table;
        unsigned char tmp[512];
        int total_bytes = (int)sizeof(file_table);

        for (int s = 0; s < sectors; s++) {
            disk_read_sector((unsigned int)(FS_START_LBA + s), tmp);
            int offset = s * 512;
            for (int b = 0; b < 512 && (offset + b) < total_bytes; b++) {
                load_buf[offset + b] = tmp[b];
            }
        }
    }
}

void fs_list_files(void) {
    terminal_print("DIRECTORY OF C:\\\n");
    int count = 0;
    for (int i = 0; i < MAX_FILES; i++) {
        if (file_table[i].used) {
            terminal_print("  ");
            terminal_print(file_table[i].name);
            terminal_print("\n");
            count++;
        }
    }
    if (count == 0) {
        terminal_print("  (NO FILES FOUND)\n");
    }
}

static int filenames_match(const char *f1, const char *f2) {
    int i = 0;
    while (f1[i] != '\0' || f2[i] != '\0') {
        char c1 = f1[i];
        char c2 = f2[i];
        if (c1 >= 'a' && c1 <= 'z') c1 -= 32;
        if (c2 >= 'a' && c2 <= 'z') c2 -= 32;

        if ((c1 == '.' || c1 == ' ') && (c2 == '.' || c2 == ' ')) {
            i++;
            continue;
        }
        if (c1 != c2) return 0;
        i++;
    }
    return 1;
}

int fs_read_file(const char *filename, unsigned char *buffer, int max_size) {
    if (!filename || !buffer || max_size <= 0) return -1;

    for (int i = 0; i < MAX_FILES; i++) {
        if (file_table[i].used) {
            if (filenames_match(file_table[i].name, filename)) {
                int copy_limit = max_size - 1;
                int bytes_to_copy = file_table[i].size < copy_limit ? file_table[i].size : copy_limit;
                for (int k = 0; k < bytes_to_copy; k++) {
                    buffer[k] = (unsigned char)file_table[i].data[k];
                }
                buffer[bytes_to_copy] = '\0';
                return bytes_to_copy;
            }
        }
    }
    return -1;
}

int fs_write_file(const char *filename, const unsigned char *buffer, int size) {
    if (!filename || !buffer || size < 0) return -1;
    if (!session_has_role(STRATA_ROLE_ADMIN)) {
        session_deny("File write requires admin role");
        return -1;
    }

    for (int i = 0; i < MAX_FILES; i++) {
        if (file_table[i].used) {
            if (filenames_match(file_table[i].name, filename)) {
                int clamped = size < (MAX_FILE_SIZE - 1) ? size : (MAX_FILE_SIZE - 1);
                file_table[i].size = clamped;
                for (int k = 0; k < clamped; k++) {
                    file_table[i].data[k] = (char)buffer[k];
                }
                file_table[i].data[clamped] = '\0';
                fs_flush_table();
                return 0;
            }
        }
    }

    for (int i = 0; i < MAX_FILES; i++) {
        if (!file_table[i].used) {
            file_table[i].used = 1;
            int j = 0;
            while (filename[j] != '\0' && j < NAME_LEN - 1) {
                file_table[i].name[j] = filename[j];
                j++;
            }
            file_table[i].name[j] = '\0';

            int clamped = size < (MAX_FILE_SIZE - 1) ? size : (MAX_FILE_SIZE - 1);
            file_table[i].size = clamped;
            for (int k = 0; k < clamped; k++) {
                file_table[i].data[k] = (char)buffer[k];
            }
            file_table[i].data[clamped] = '\0';
            fs_flush_table();
            return 0;
        }
    }
    return -1;
}

int fs_rename_file(const char *old_name, const char *new_name) {
    if (!old_name || !new_name) return -1;
    if (!session_has_role(STRATA_ROLE_ADMIN)) {
        session_deny("File rename requires admin role");
        return -1;
    }

    for (int i = 0; i < MAX_FILES; i++) {
        if (file_table[i].used) {
            if (filenames_match(file_table[i].name, old_name)) {
                int j = 0;
                while (new_name[j] != '\0' && j < NAME_LEN - 1) {
                    file_table[i].name[j] = new_name[j];
                    j++;
                }
                file_table[i].name[j] = '\0';
                fs_flush_table();
                return 0;
            }
        }
    }
    return -1;
}

int fs_get_file_count(void) {
    int count = 0;
    for (int i = 0; i < MAX_FILES; i++) {
        if (file_table[i].used) count++;
    }
    return count;
}

int fs_get_file_info(int index, char *name_buf, int *size_out) {
    if (!name_buf || index < 0) return 0;

    int active_count = 0;
    for (int i = 0; i < MAX_FILES; i++) {
        if (file_table[i].used) {
            if (active_count == index) {
                int j = 0;
                while (file_table[i].name[j] != '\0' && j < NAME_LEN - 1) {
                    name_buf[j] = file_table[i].name[j];
                    j++;
                }
                name_buf[j] = '\0';
                if (size_out) *size_out = file_table[i].size;
                return 1;
            }
            active_count++;
        }
    }
    return 0;
}

int fs_delete_file(const char *filename) {
    if (!filename) return -1;
    if (!session_has_role(STRATA_ROLE_ADMIN)) {
        session_deny("File delete requires admin role");
        return -1;
    }

    for (int i = 0; i < MAX_FILES; i++) {
        if (file_table[i].used && filenames_match(file_table[i].name, filename)) {
            file_table[i].used = 0;
            file_table[i].name[0] = '\0';
            file_table[i].size = 0;
            file_table[i].data[0] = '\0';
            fs_flush_table();
            return 0;
        }
    }
    return -1;
}
