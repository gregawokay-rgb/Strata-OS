#ifndef FS_H
#define FS_H

typedef struct {
    char name[32];
    unsigned int size;
    const char* content;
} FileEntryPublic;

void fs_init(void);
void fs_list_files(void);
int fs_read_file(const char *filename, unsigned char *buffer, int max_size);
int fs_write_file(const char *filename, const unsigned char *buffer, int size);
int fs_rename_file(const char *old_name, const char *new_name);
int fs_delete_file(const char *filename);

// Dynamic query API for GUI File Manager
int fs_get_file_count(void);
int fs_get_file_info(int index, char *name_buf, int *size_out);

#endif
