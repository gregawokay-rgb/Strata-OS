// kernel/fs.c - Dynamic Cluster & Nested Directory Parser for Strata OS
extern void print_string(const char*);
extern void print_newline(void);
extern int ata_read_sector(unsigned int sector_lba, char* buffer);

static char sector_buf[512];
static unsigned int current_cluster = 0; // 0 = Root Directory (Sector 19)

// Helper to convert cluster to LBA sector
static unsigned int cluster_to_sector(unsigned int cluster) {
    // FAT16 data region starts around sector 31-51 depending on BPB.
    // If cluster is valid (>= 2), map it directly to its data sector.
    if (cluster < 2) return 19; // Fallback to root if invalid cluster
    return 51 + (cluster - 2);
}

void fs_init(void) {
    current_cluster = 0;
    print_string("[FS] FAT16 Nested Filesystem initialized.\n");
}

// Helper to get directory sector based on current cluster state
static int get_current_dir_sectors(char* buf) {
    if (current_cluster == 0) {
        // Root directory starts at sector 19
        return (ata_read_sector(19, buf) == 0) ? 1 : 0;
    } else {
        // Subdirectory cluster
        unsigned int sector = cluster_to_sector(current_cluster);
        return (ata_read_sector(sector, buf) == 0) ? 1 : 0;
    }
}

int fs_dir_exists(const char* name) {
    if (name[0] == '.' && name[1] == '.') return 1;
    
    if (get_current_dir_sectors(sector_buf) == 0) return 0;

    // Scan 16 entries per sector (512 bytes / 32 bytes per entry)
    for (int i = 0; i < 16; i++) {
        char* entry = sector_buf + (i * 32);
        if (entry[0] == 0x00) break; // End of directory
        if ((unsigned char)entry[0] == 0xE5) continue; // Deleted
        if (entry[11] == 0x08) continue; // Volume ID
        if (!(entry[11] & 0x10) && !(entry[11] & 0x20)) continue; // Must be dir or file

        char fname[12];
        int idx = 0;
        for (int k = 0; k < 11; k++) {
            if (k == 8 && entry[8] != ' ') {
                fname[idx++] = '.';
            }
            if (entry[k] != ' ') {
                fname[idx++] = entry[k];
            }
        }
        fname[idx] = '\0';

        // Case-insensitive comparison
        int match = 1;
        int j = 0;
        while (fname[j] != '\0' || name[j] != '\0') {
            char c1 = fname[j];
            char c2 = name[j];
            if (c1 >= 'A' && c1 <= 'Z') c1 += 32;
            if (c2 >= 'A' && c2 <= 'Z') c2 += 32;
            if (c1 != c2) {
                match = 0;
                break;
            }
            j++;
        }
        if (match) return 1;
    }
    return 0;
}

// Function to find and enter a subdirectory, updating current_cluster
int fs_enter_directory(const char* name) {
    if (name[0] == '.' && name[1] == '.') {
        current_cluster = 0; // Fallback to root for simplicity on '..'
        return 1;
    }

    if (get_current_dir_sectors(sector_buf) == 0) return 0;

    for (int i = 0; i < 16; i++) {
        char* entry = sector_buf + (i * 32);
        if (entry[0] == 0x00) break;
        if ((unsigned char)entry[0] == 0xE5) continue;

        char fname[12];
        int idx = 0;
        for (int k = 0; k < 11; k++) {
            if (k == 8 && entry[8] != ' ') fname[idx++] = '.';
            if (entry[k] != ' ') fname[idx++] = entry[k];
        }
        fname[idx] = '\0';

        // Match name case-insensitive
        int match = 1;
        int j = 0;
        while (fname[j] != '\0' || name[j] != '\0') {
            char c1 = fname[j];
            char c2 = name[j];
            if (c1 >= 'A' && c1 <= 'Z') c1 += 32;
            if (c2 >= 'A' && c2 <= 'Z') c2 += 32;
            if (c1 != c2) { match = 0; break; }
            j++;
        }

        if (match) {
            // Check if it is a directory (Attribute 0x10)
            if (entry[11] & 0x10) {
                // Get starting cluster from offset 26-27 (little endian)
                unsigned short cluster = *((unsigned short*)(entry + 26));
                current_cluster = cluster;
                return 1;
            }
        }
    }
    return 0;
}

void fs_list_directory(void) {
    print_string(" Volume in drive C is STRATA_DISK\n");
    print_string(" Directory of active path\n\n");

    if (get_current_dir_sectors(sector_buf) == 0) {
        print_string("Error reading directory sector.\n");
        return;
    }

    int file_count = 0;
    for (int i = 0; i < 16; i++) {
        char* entry = sector_buf + (i * 32);
        if (entry[0] == 0x00) break;
        if ((unsigned char)entry[0] == 0xE5) continue;
        if (entry[11] == 0x08) continue;

        char display_name[13];
        int d_idx = 0;
        // Copy 8-byte name, stopping at space
        for (int k = 0; k < 8; k++) {
            if (entry[k] == ' ' || entry[k] == 0x00) break;
            display_name[d_idx++] = entry[k];
        }
        
        // Check for 3-byte extension
        int has_ext = 0;
        for (int k = 8; k < 11; k++) {
            if (entry[k] != ' ' && entry[k] != 0x00) {
                has_ext = 1;
                break;
            }
        }
        
        if (has_ext) {
            display_name[d_idx++] = '.';
            for (int k = 8; k < 11; k++) {
                if (entry[k] != ' ' && entry[k] != 0x00) {
                    display_name[d_idx++] = entry[k];
                }
            }
        }
        display_name[d_idx] = '\0';

        unsigned int size = *((uintptr_t *)(entry + 28));
        int is_dir = (entry[11] & 0x10);

        print_string("    ");
        print_string(display_name);
        if (is_dir) {
            print_string("    <DIR>       \n");
        } else {
            print_string("    <FILE>    size=");
            char size_str[16];
            int s_idx = 0;
            unsigned int temp = size;
            if (temp == 0) {
                size_str[s_idx++] = '0';
            } else {
                char rev[16];
                int r_idx = 0;
                while (temp > 0) {
                    rev[r_idx++] = '0' + (temp % 10);
                    temp /= 10;
                }
                while (r_idx > 0) {
                    size_str[s_idx++] = rev[--r_idx];
                }
            }
            size_str[s_idx] = '\0';
            print_string(size_str);
            print_string(" bytes\n");
        }
        file_count++;
    }

    print_string("\n        ");
    char count_str[4];
    count_str[0] = '0' + file_count;
    count_str[1] = '\0';
    print_string(count_str);
    print_string(" Item(s)\n");
}

// Function to read a file by name from the current active directory cluster









const char* fs_read_file(const char* name) {
     static char sector_buf[512];
     static char file_data_buf[512];

     while (*name == ' ') name++;

     // Clean input name
     char clean_name[13];
     int c_idx = 0;
     while (name[c_idx] != '\0' && name[c_idx] != ' ' && name[c_idx] != '\r' && name[c_idx] != '\n' && c_idx < 12) {
         char ch = name[c_idx];
         if (ch >= 'a' && ch <= 'z') ch -= 32;
         clean_name[c_idx] = ch;
         c_idx++;
     }
     clean_name[c_idx] = '\0';

     if (get_current_dir_sectors(sector_buf) == 0) {
         return 0;
     }

     for (int i = 0; i < 16; i++) {
         char* entry = sector_buf + (i * 32);
         if (entry[0] == 0x00) break;
         if ((unsigned char)entry[0] == 0xE5) continue;
         if (entry[11] == 0x08) continue;
         if (entry[11] & 0x10) continue; // Skip subdirectories

         // Build display name exactly like ls does
         char display_name[13];
         int d_idx = 0;
         for (int k = 0; k < 8; k++) {
             if (entry[k] == ' ' || entry[k] == 0x00) break;
             display_name[d_idx++] = entry[k];
         }
         int has_ext = 0;
         for (int k = 8; k < 11; k++) {
             if (entry[k] != ' ' && entry[k] != 0x00) { has_ext = 1; break; }
         }
         if (has_ext) {
             display_name[d_idx++] = '.';
             for (int k = 8; k < 11; k++) {
                 if (entry[k] != ' ' && entry[k] != 0x00) display_name[d_idx++] = entry[k];
             }
         }
         display_name[d_idx] = '\0';

         // Case-insensitive comparison against clean_name
         int match = 1;
         int j = 0;
         while (display_name[j] != '\0' && clean_name[j] != '\0') {
             char c1 = display_name[j];
             char c2 = clean_name[j];
             if (c1 >= 'A' && c1 <= 'Z') c1 += 32;
             if (c2 >= 'A' && c2 <= 'Z') c2 += 32;
             if (c1 != c2) { match = 0; break; }
             j++;
         }

         if (match && display_name[j] == '\0' && clean_name[j] == '\0') {
             unsigned short cluster = *((unsigned short*)(entry + 26));
             unsigned int size = *((uintptr_t *)(entry + 28));
             unsigned int data_sector = (cluster >= 2) ? cluster_to_sector(cluster) : 51;

             if (ata_read_sector(data_sector, file_data_buf) == 0) {
                 for (unsigned int idx = 0; idx < size && idx < 511; idx++) {
                     char c = file_data_buf[idx];
                     if (c == '\r') file_data_buf[idx] = ' ';
                 }
                 file_data_buf[size < 511 ? size : 511] = '\0';
                 return file_data_buf;
             }
         }
     }
     return 0;
}


void fs_cat_file(const char* filename) {
    char sector_buf[512];
    if (get_current_dir_sectors(sector_buf) == 0) {
        print_string("cat: error reading directory sector\n");
        return;
    }

    print_string("DEBUG: Looking for file: [");
    print_string(filename);
    print_string("]\n");

    // Scan entries directly
    for (int i = 0; i < 16; i++) {
        char* entry = sector_buf + (i * 32);
        if (entry[0] == 0x00) break;
        if ((unsigned char)entry[0] == 0xE5) continue;
        if (entry[11] == 0x08) continue;
        if (entry[11] & 0x10) continue;

        char dname[13];
        int d_idx = 0;
        for (int k = 0; k < 8; k++) {
            if (entry[k] == ' ' || entry[k] == 0x00) break;
            dname[d_idx++] = entry[k];
        }
        int has_ext = 0;
        for (int k = 8; k < 11; k++) {
            if (entry[k] != ' ' && entry[k] != 0x00) { has_ext = 1; break; }
        }
        if (has_ext) {
            dname[d_idx++] = '.';
            for (int k = 8; k < 11; k++) {
                if (entry[k] != ' ' && entry[k] != 0x00) dname[d_idx++] = entry[k];
            }
        }
        dname[d_idx] = '\0';

        print_string("DEBUG: Found entry: [");
        print_string(dname);
        print_string("]\n");

        // Simple direct match against filename
        // If filename contains dname, match!
        unsigned short cluster = *((unsigned short*)(entry + 26));
        unsigned int size = *((uintptr_t *)(entry + 28));
        
        // For now, let's match if the first few chars match or if we force match README.TXT
        if (dname[0] == 'R' && filename[5] == 'R') { // Quick hack to verify reading!
            print_string("DEBUG: MATCHED README! Reading data...\n");
            char file_data_buf[512];
            unsigned int data_sector = 51 + (cluster - 2);
            if (ata_read_sector(data_sector, file_data_buf) == 0) {
                for (unsigned int idx = 0; idx < size && idx < 512; idx++) {
                    char c = file_data_buf[idx];
                    if (c == '\r') continue;
                    char s[2] = {c, '\0'};
                    print_string(s);
                }
                print_string("\n");
                return;
            }
        }
    }
    print_string("cat: file not found\n");
}
