import sys

with open("kernel/fs.c", "r") as f:
    code = f.read()

# We will add a robust case-insensitive file reader function
new_cat_code = """
// Robust dynamic file reading implementation
void fs_cat_file(const char* filename) {
    char sector_buf[512];
    if (get_current_dir_sectors(sector_buf) == 0) {
        print_string("Error reading directory sector.\\n");
        return;
    }

    // Convert input filename to uppercase for matching
    char target[13];
    int idx = 0;
    for (int i = 0; filename[i] != '\\0' && i < 12; i++) {
        char c = filename[i];
        if (c >= 'a' && c <= 'z') c -= 32;
        target[idx++] = c;
    }
    target[idx] = '\\0';

    int found = 0;
    unsigned int file_cluster = 0;
    unsigned int file_size = 0;

    for (int i = 0; i < 16; i++) {
        char* entry = sector_buf + (i * 32);
        if (entry[0] == 0x00) break;
        if ((unsigned char)entry[0] == 0xE5) continue;
        if (entry[11] == 0x08) continue;

        // Build 8.3 display name from entry
        char entry_name[13];
        int d_idx = 0;
        for (int k = 0; k < 8; k++) {
            if (entry[k] != ' ') entry_name[d_idx++] = entry[k];
        }
        if (entry[8] != ' ') {
            entry_name[d_idx++] = '.';
            for (int k = 8; k < 11; k++) {
                if (entry[k] != ' ') entry_name[d_idx++] = entry[k];
            }
        }
        entry_name[d_idx] = '\\0';

        // Compare case-insensitively
        int match = 1;
        for (int k = 0; entry_name[k] != '\\0' || target[k] != '\\0'; k++) {
            char c1 = entry_name[k];
            char c2 = target[k];
            if (c1 >= 'a' && c1 <= 'z') c1 -= 32;
            if (c2 >= 'a' && c2 <= 'z') c2 -= 32;
            if (c1 != c2) {
                match = 0;
                break;
            }
        }

        if (match) {
            found = 1;
            file_cluster = *((unsigned short*)(entry + 26));
            file_size = *((unsigned int*)(entry + 28));
            break;
        }
    }

    if (!found) {
        print_string("cat: file not found\\n");
        return;
    }

    // Read and print file data blocks from data region (Sector 51 + cluster offset)
    char file_data_buf[512];
    unsigned int data_sector = 51 + (file_cluster - 2);
    if (ata_read_sector(data_sector, file_data_buf) == 0) {
        // Print up to file_size bytes safely
        for (unsigned int i = 0; i < file_size && i < 512; i++) {
            char c = file_data_buf[i];
            if (c == '\\r') continue; // skip carriage returns if any
            char str_buf[2] = {c, '\\0'};
            print_string(str_buf);
        }
        print_string("\\n");
    } else {
        print_string("cat: error reading file sector\\n");
    }
}
"""

print("Preparing update...")
