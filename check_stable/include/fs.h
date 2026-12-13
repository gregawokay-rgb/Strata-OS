#ifndef FS_H
#define FS_H

typedef struct {
    char filename[32];
    unsigned int size;
    unsigned int block_cluster;
} FileEntry;

void fs_init(void);
void fs_list_directory(void);
int fs_create_file(const char* name, unsigned int size);
int fs_dir_exists(const char* name);
int fs_enter_directory(const char* name);
const char* fs_read_file(const char* name);

#endif
