import os

fs_path = "kernel/fs.c"
with open(fs_path, "r") as f:
    code = f.read()

# Let's replace fs_read_file with a clean, robust version that correctly calculates data sectors
old_fs_read_file = """const char* fs_read_file(const char* name) {
     static char sector_buf[512];
     static char file_data_buf[512];

     // Clean input name (remove spaces, newlines, carriage returns)
     char clean_name[13];
     int c_idx = 0;
     while (name[c_idx] != '\\0' && name[c_idx] != ' ' && name[c_idx] != '\\r' && name[c_idx] != '\\n' && c_idx < 12) {
         clean_name[c_idx] = name[c_idx];
         c_idx++;
     }
     clean_name[c_idx] = '\\0';

     // Call the exact same function that ls uses to load the directory!
     if (get_current_dir_sectors(sector_buf) != 0) {
         return 0;
     }

     // Scan the 16 entries in the directory sector buffer
     for (int i = 0; i < 16; i++) {
         char* entry = sector_buf + (i * 32);
         if (entry[0] == 0x00) break;
         if ((unsigned char)entry[0] == 0xE5) continue;
         if (entry[11] == 0x08) continue;
         if (entry[11] & 0x10) continue; // Skip subdirectories, we want files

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
         display_name[d_idx] = '\\0';

         // Case-insensitive comparison
         int match = 1;
         int j = 0;
         while (display_name[j] != '\\0' && clean_name[j] != '\\0') {
             char c1 = display_name[j];
             char c2 = clean_name[j];
             if (c1 >= 'A' && c1 <= 'Z') c1 += 32;
             if (c2 >= 'A' && c2 <= 'Z') c2 += 32;
             if (c1 != c2) { match = 0; break; }
             j++;
         }

         if (match && display_name[j] == '\\0' && clean_name[j] == '\\0') {
             unsigned short cluster = *((unsigned short*)(entry + 26));
             unsigned int size = *((unsigned int*)(entry + 28));
             unsigned int data_sector = 51 + (cluster - 2);

             if (ata_read_sector(data_sector, file_data_buf) == 0) {
                 file_data_buf[size < 511 ? size : 511] = '\\0';
                 return file_data_buf;
             }
         }
     }
     return 0;
}"""

new_fs_read_file = """const char* fs_read_file(const char* name) {
     static char sector_buf[512];
     static char file_data_buf[512];

     char clean_name[13];
     int c_idx = 0;
     while (name[c_idx] != '\\0' && name[c_idx] != ' ' && name[c_idx] != '\\r' && name[c_idx] != '\\n' && c_idx < 12) {
         clean_name[c_idx] = name[c_idx];
         c_idx++;
     }
     clean_name[c_idx] = '\\0';

     if (get_current_dir_sectors(sector_buf) != 0) {
         return 0;
     }

     for (int i = 0; i < 16; i++) {
         char* entry = sector_buf + (i * 32);
         if (entry[0] == 0x00) break;
         if ((unsigned char)entry[0] == 0xE5) continue;
         if (entry[11] == 0x08) continue;
         if (entry[11] & 0x10) continue;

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
         display_name[d_idx] = '\\0';

         int match = 1;
         int j = 0;
         while (display_name[j] != '\\0' && clean_name[j] != '\\0') {
             char c1 = display_name[j];
             char c2 = clean_name[j];
             if (c1 >= 'A' && c1 <= 'Z') c1 += 32;
             if (c2 >= 'A' && c2 <= 'Z') c2 += 32;
             if (c1 != c2) { match = 0; break; }
             j++;
         }

         if (match && display_name[j] == '\\0' && clean_name[j] == '\\0') {
             unsigned short cluster = *((unsigned short*)(entry + 26));
             unsigned int size = *((unsigned int*)(entry + 28));
             
             // Robust cluster-to-sector translation
             unsigned int data_sector = (cluster >= 2) ? (51 + (cluster - 2)) : 51;

             if (ata_read_sector(data_sector, file_data_buf) == 0) {
                 for (unsigned int idx = 0; idx < size && idx < 511; idx++) {
                     char c = file_data_buf[idx];
                     if (c == '\\r') file_data_buf[idx] = ' '; // normalize carriage returns
                 }
                 file_data_buf[size < 511 ? size : 511] = '\\0';
                 return file_data_buf;
             }
         }
     }
     return 0;
}"""

if old_fs_read_file in code:
    code = code.replace(old_fs_read_file, new_fs_read_file)
    with open(fs_path, "w") as f:
        f.write(code)
    print("[*] Successfully patched fs_read_file in kernel/fs.c")
else:
    print("[!] Warning: Exact match for fs_read_file not found, appending or checking manually.")

