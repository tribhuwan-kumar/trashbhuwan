#if __linux__
#ifndef HEADERS_H
#define HEADERS_H

#include <stddef.h>

typedef struct {
    char *mountpoint;   /* NULL for home trash */
    char *files_dir;
    char *info_dir;
    int is_home;
} TrashLocation;

const char *get_user_name(void);
char *get_home_trash_files_dir(void);
char *get_home_trash_info_dir(void);
char *get_absolute_path(const char *relPath);
char *resolve_parent_dir(const char *path);
char *percent_encode_path(const char *path);
int is_directory_empty(const char *path);
int percent_decode_path(const char *in, char *out, size_t out_sz);
int is_valid_shared_trash_admin_dir(const char *path);
int find_mountpoint(const char *path, char *result, size_t result_size);

int get_trash_dirs_for_path(const char *source_path, char **files_dir,
                            char **info_dir, char **mount_root);
int collect_trash_locations(TrashLocation **out, size_t *count);
void free_trash_locations(TrashLocation *locs, size_t count);

int put_file_to_trash(const char *inputPath);
void list_all_trashed_files(void);
void restore_trashed_file(const char *fileName);
void restore_trashed_file_on_dest(const char *fileName, const char *destPath);
void delete_trashed_file(const char *fileName);
void empty_all_trash(void);

#endif
#endif
