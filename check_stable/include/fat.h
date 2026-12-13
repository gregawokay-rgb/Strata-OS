#ifndef FAT_H
#define FAT_H

void fat_init(void);
int fat_file_exists(const char* filename);
unsigned int fat_get_file_size(const char* filename);
const char* fat_read_file(const char* filename);

#endif
