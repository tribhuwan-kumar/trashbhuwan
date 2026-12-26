#if __linux__
#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700

#include <dirent.h>
#include <errno.h>
#include <ftw.h>
#include <libgen.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "./headers.h"
#include "../common/utils.h"

// Fs
static int path_exists_lstat(const char *path) {
    struct stat st;
    return lstat(path, &st) == 0;
}

static int run_mv(const char *src, const char *dst) {
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        char *args[] = { "mv", "--", (char *)src, (char *)dst, NULL };
        execvp("mv", args);
        _exit(127);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) return -1;
    return (WIFEXITED(status) && WEXITSTATUS(status) == 0) ? 0 : -1;
}

static int move_path(const char *src, const char *dst) {
    if (rename(src, dst) == 0) return 0;
    if (errno == EXDEV) return run_mv(src, dst);
    return -1;
}

static int unlink_cb(const char *fpath, const struct stat *sb,
    int typeflag, struct FTW *ftwbuf) {
    (void)sb; (void)typeflag; (void)ftwbuf;
    return remove(fpath);
}

static int remove_recursive(const char *path) {
    return nftw(path, unlink_cb, 64, FTW_DEPTH | FTW_PHYS);
}

static int mkdir_p(const char *path) {
    char copy[PATH_MAX];
    if (snprintf(copy, sizeof(copy), "%s", path) >= (int)sizeof(copy)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    for (char *p = copy + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(copy, 0700) != 0 && errno != EEXIST) return -1;
            *p = '/';
        }
    }
    if (mkdir(copy, 0700) != 0 && errno != EEXIST) return -1;
    return 0;
}

static unsigned long long g_size_acc = 0;
static int size_cb(const char *fpath, const struct stat *sb,
        int typeflag, struct FTW *ftwbuf) {
    (void)fpath; (void)typeflag; (void)ftwbuf;
    g_size_acc += (unsigned long long)sb->st_blocks * 512ULL;
    return 0;
}

static unsigned long long path_disk_usage(const char *path) {
    g_size_acc = 0;
    nftw(path, size_cb, 64, FTW_PHYS);
    return g_size_acc;
}

static void format_size(unsigned long long bytes, char *buf, size_t buf_sz) {
    const char *units[] = { "B", "K", "M", "G", "T" };
    double val = (double)bytes;
    int u = 0;
    while (val >= 1024.0 && u < 4) { val /= 1024.0; u++; }
    if (u == 0) snprintf(buf, buf_sz, "%lluB", bytes);
    else snprintf(buf, buf_sz, "%.1f%s", val, units[u]);
}

/* Synchronized collision naming across BOTH files/ and info/ */
static int pick_unique_trash_name(const char *base_name, const char *files_dir, const char *info_dir, char *out_name, size_t out_sz) {
    char fpath[PATH_MAX], ipath[PATH_MAX];
    for (int counter = 0; counter < 100000; counter++) {
        if (counter == 0) {
            snprintf(out_name, out_sz, "%s", base_name);
        } else {
            snprintf(out_name, out_sz, "%s-%d", base_name, counter);
        }
        snprintf(fpath, sizeof(fpath), "%s/%s", files_dir, out_name);
        snprintf(ipath, sizeof(ipath), "%s/%s.trashinfo", info_dir, out_name);
        if (!path_exists_lstat(fpath) && !path_exists_lstat(ipath)) {
            return 0;
        }
    }
    errno = EEXIST;
    return -1;
}

static int write_trash_info(const char *info_dir, const char *trash_name, const char *recorded_path) {
    char ipath[PATH_MAX];
    if (snprintf(ipath, sizeof(ipath), "%s/%s.trashinfo", info_dir, trash_name) >= (int)sizeof(ipath)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    char *encoded = percent_encode_path(recorded_path);
    if (!encoded) {
        errno = ENOMEM;
        return -1;
    }

    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char ts[32];
    strftime(ts, sizeof(ts), "%Y-%m-%dT%H:%M:%S", tm_info);

    FILE *f = fopen(ipath, "w");
    if (!f) {
        int saved = errno;
        free(encoded);
        errno = saved;
        return -1;
    }

    int err = (fprintf(f, "[Trash Info]\nPath=%s\nDeletionDate=%s\n", encoded, ts) < 0);
    free(encoded);
    if (fclose(f) != 0 || err) return -1;
    return 0;
}

static int read_original_path(const char *info_path, const char *mountpoint, char *out_path, size_t out_sz) {
    FILE *f = fopen(info_path, "r");
    if (!f) return -1;

    char line[PATH_MAX * 3];
    int found = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "Path=", 5) == 0) {
            char *p = line + 5;
            p[strcspn(p, "\r\n")] = '\0';

            char decoded[PATH_MAX];
            if (percent_decode_path(p, decoded, sizeof(decoded)) != 0) {
                break;
            }
            if (decoded[0] != '/' && mountpoint != NULL) {
                if (snprintf(out_path, out_sz, "%s/%s", mountpoint, decoded) >= (int)out_sz) {
                    break;
                }
            } else {
                if (snprintf(out_path, out_sz, "%s", decoded) >= (int)out_sz) {
                    break;
                }
            }
            found = 1;
            break;
        }
    }
    fclose(f);
    return found ? 0 : -1;
}

int put_file_to_trash(const char *inputPath) {
    char *abs_path = get_absolute_path(inputPath);
    if (!abs_path || !path_exists_lstat(abs_path)) {
        fprintf(stderr, "'%s' doesn't exist!!\n", inputPath);
        free(abs_path);
        return -1;
    }

    char *files_dir = NULL, *info_dir = NULL, *mount_root = NULL;
    if (get_trash_dirs_for_path(abs_path, &files_dir, &info_dir, &mount_root) != 0) {
        free(abs_path);
        return -1;
    }

    char *path_copy = strdup(abs_path);
    char *base = basename(path_copy);
    char trash_name[NAME_MAX + 32];
    if (pick_unique_trash_name(base, files_dir, info_dir, trash_name, sizeof(trash_name)) != 0) {
        perror("Failed to pick unique trash name");
        free(path_copy); free(files_dir); free(info_dir); free(mount_root); free(abs_path);
        return -1;
    }

    /* Per FreeDesktop spec, store path relative to mount root for volume trash */
    const char *recorded = abs_path;
    if (mount_root) {
        size_t mlen = strlen(mount_root);
        if (strncmp(abs_path, mount_root, mlen) == 0 && abs_path[mlen] == '/') {
            recorded = abs_path + mlen + 1;
        }
    }

    char dst_path[PATH_MAX];
    snprintf(dst_path, sizeof(dst_path), "%s/%s", files_dir, trash_name);

    /* Write .trashinfo before moving so we never leave an untracked file */
    if (write_trash_info(info_dir, trash_name, recorded) != 0) {
        perror("Failed to create .trashinfo");
        free(path_copy); free(files_dir); free(info_dir); free(mount_root); free(abs_path);
        return -1;
    }

    if (move_path(abs_path, dst_path) != 0) {
        perror("Failed to trash file");
        char ipath[PATH_MAX];
        snprintf(ipath, sizeof(ipath), "%s/%s.trashinfo", info_dir, trash_name);
        remove(ipath);
        free(path_copy); free(files_dir); free(info_dir); free(mount_root); free(abs_path);
        return -1;
    }

    free(path_copy);
    free(files_dir);
    free(info_dir);
    free(mount_root);
    free(abs_path);
    return 0;
}

void list_all_trashed_files(void) {
    TrashLocation *locs = NULL;
    size_t count = 0;
    collect_trash_locations(&locs, &count);

    int sizeWidth = 8;
    int dirWidth = 0;
    int any_items = 0;
    unsigned long long total_bytes = 0;

    for (size_t i = 0; i < count; i++) {
        DIR *dir = opendir(locs[i].files_dir);
        if (!dir) continue;
        struct dirent *entry;
        while ((entry = readdir(dir)) != NULL) {
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
            char ipath[PATH_MAX], orig_path[PATH_MAX];
            snprintf(ipath, sizeof(ipath), "%s/%s.trashinfo", locs[i].info_dir, entry->d_name);
            if (read_original_path(ipath, locs[i].mountpoint, orig_path, sizeof(orig_path)) == 0) {
                char *dir_str = dirname(orig_path);
                int len = (int)strlen(dir_str);
                if (len > dirWidth) dirWidth = len;
                any_items = 1;
            }
        }
        closedir(dir);
    }

    if (!any_items) {
        printf("Trash is empty!!\n");
        free_trash_locations(locs, count);
        return;
    }

    dirWidth += 4;
    printf("%s%-*s%s %s%-*s%s %s%-s%s\n", YELLOW, sizeWidth, __size_char, NC, YELLOW, dirWidth, __deleted_from_char, NC, YELLOW, __files_dirs_char, NC);

    /* Print entries across all trash locations */
    for (size_t i = 0; i < count; i++) {
        DIR *dir = opendir(locs[i].files_dir);
        if (!dir) continue;
        struct dirent *entry;
        while ((entry = readdir(dir)) != NULL) {
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
            char fpath[PATH_MAX], ipath[PATH_MAX], orig_path[PATH_MAX];
            snprintf(fpath, sizeof(fpath), "%s/%s", locs[i].files_dir, entry->d_name);
            snprintf(ipath, sizeof(ipath), "%s/%s.trashinfo", locs[i].info_dir, entry->d_name);

            if (read_original_path(ipath, locs[i].mountpoint, orig_path, sizeof(orig_path)) == 0) {
                unsigned long long sz = path_disk_usage(fpath);
                total_bytes += sz;
                char sz_buf[32];
                format_size(sz, sz_buf, sizeof(sz_buf));
                char *dir_str = dirname(orig_path);
                formatting(sz_buf, dir_str, entry->d_name, sizeWidth, dirWidth);
            }
        }
        closedir(dir);
    }

    char total_buf[32];
    format_size(total_bytes, total_buf, sizeof(total_buf));
    printf("%s%-*s%s %s%-*s%s %s%-s%s\n", YELLOW, sizeWidth, total_buf, NC, YELLOW, dirWidth, __total_size_char, NC, YELLOW, __dash_char, NC);

    free_trash_locations(locs, count);
}

void restore_trashed_file(const char *fileName) {
    TrashLocation *locs = NULL;
    size_t count = 0;
    collect_trash_locations(&locs, &count);

    for (size_t i = 0; i < count; i++) {
        char fpath[PATH_MAX], ipath[PATH_MAX], orig_path[PATH_MAX];
        snprintf(fpath, sizeof(fpath), "%s/%s", locs[i].files_dir, fileName);
        snprintf(ipath, sizeof(ipath), "%s/%s.trashinfo", locs[i].info_dir, fileName);

        if (!path_exists_lstat(fpath)) continue;

        if (read_original_path(ipath, locs[i].mountpoint, orig_path, sizeof(orig_path)) != 0) {
            fprintf(stderr, "Couldn't find restoring destination for '%s'\n", fileName);
            free_trash_locations(locs, count);
            return;
        }

        char *orig_copy = strdup(orig_path);
        char *orig_dir = dirname(orig_copy);
        mkdir_p(orig_dir);
        free(orig_copy);

        if (move_path(fpath, orig_path) == 0) {
            remove(ipath);
        } else {
            fprintf(stderr, "Failed to restore '%s'\n", fileName);
        }
        free_trash_locations(locs, count);
        return;
    }

    fprintf(stderr, "Couldn't find '%s' in trash!!\n", fileName);
    free_trash_locations(locs, count);
}

void restore_trashed_file_on_dest(const char *fileName, const char *destPath) {
    if (!path_exists_lstat(destPath)) {
        fprintf(stderr, "Not a valid destination '%s'\n", destPath);
        return;
    }

    TrashLocation *locs = NULL;
    size_t count = 0;
    collect_trash_locations(&locs, &count);

    for (size_t i = 0; i < count; i++) {
        char fpath[PATH_MAX], ipath[PATH_MAX], dst_path[PATH_MAX];
        snprintf(fpath, sizeof(fpath), "%s/%s", locs[i].files_dir, fileName);
        snprintf(ipath, sizeof(ipath), "%s/%s.trashinfo", locs[i].info_dir, fileName);

        if (!path_exists_lstat(fpath)) continue;

        snprintf(dst_path, sizeof(dst_path), "%s/%s", destPath, fileName);
        if (move_path(fpath, dst_path) == 0) {
            remove(ipath);
        } else {
            fprintf(stderr, "Failed to restore '%s'\n", fileName);
        }
        free_trash_locations(locs, count);
        return;
    }

    fprintf(stderr, "Couldn't find '%s' in trash!!\n", fileName);
    free_trash_locations(locs, count);
}

void delete_trashed_file(const char *fileName) {
    TrashLocation *locs = NULL;
    size_t count = 0;
    collect_trash_locations(&locs, &count);

    for (size_t i = 0; i < count; i++) {
        char fpath[PATH_MAX], ipath[PATH_MAX];
        snprintf(fpath, sizeof(fpath), "%s/%s", locs[i].files_dir, fileName);
        snprintf(ipath, sizeof(ipath), "%s/%s.trashinfo", locs[i].info_dir, fileName);

        if (!path_exists_lstat(fpath) && !path_exists_lstat(ipath)) continue;

        if (path_exists_lstat(fpath) && remove_recursive(fpath) != 0) {
            perror("Error deleting trashed file");
        }
        if (path_exists_lstat(ipath) && remove(ipath) != 0) {
            perror("Error deleting .trashinfo file");
        }
        free_trash_locations(locs, count);
        return;
    }

    fprintf(stderr, "'%s' not found in trash!!\n", fileName);
    free_trash_locations(locs, count);
}

static void clear_dir_contents(const char *dir_path) {
    DIR *dir = opendir(dir_path);
    if (!dir) return;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        char full[PATH_MAX];
        snprintf(full, sizeof(full), "%s/%s", dir_path, entry->d_name);
        if (remove_recursive(full) != 0) {
            perror("Error deleting trash entry");
        }
    }
    closedir(dir);
}

void empty_all_trash(void) {
    TrashLocation *locs = NULL;
    size_t count = 0;
    collect_trash_locations(&locs, &count);

    int all_empty = 1;
    for (size_t i = 0; i < count; i++) {
        if (!is_directory_empty(locs[i].files_dir) ||
                !is_directory_empty(locs[i].info_dir)) {
            all_empty = 0;
            break;
        }
    }
    if (all_empty || !ask_confirmation()) {
        free_trash_locations(locs, count);
        return;
    }

    for (size_t i = 0; i < count; i++) {
        clear_dir_contents(locs[i].files_dir);
        clear_dir_contents(locs[i].info_dir);
    }

    free_trash_locations(locs, count);
}

/* Reuse an existing user-owned directory without calling mkdir()/chmod().
   Create it with 0700 only if it does not exist yet. */
static int ensure_user_trash_dir(const char *path) {
    struct stat st;

    if (lstat(path, &st) == 0) {
        if (!S_ISDIR(st.st_mode)) {
            errno = ENOTDIR;
            return -1;
        }
        if (st.st_uid != getuid()) {
            errno = EPERM;
            return -1;
        }
        if (access(path, W_OK | X_OK) != 0) {
            return -1; /* preserves EACCES / EROFS */
        }
        return 0;
    }

    if (errno != ENOENT) {
        return -1;
    }

    if (mkdir(path, 0700) != 0) {
        return -1; /* preserves EACCES / EROFS / EPERM */
    }

    if (lstat(path, &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != getuid()) {
        errno = EPERM;
        return -1;
    }
    return access(path, W_OK | X_OK);
}

/** 
    FreeDesktop Trash Spec 1.0:
    <mount>/.Trash must exist, be a real directory (not a symlink),
    and have the sticky bit (S_ISVTX) set.
*/
int is_valid_shared_trash_admin_dir(const char *path) {
    struct stat st;
    if (lstat(path, &st) != 0) return 0;
    return S_ISDIR(st.st_mode) && (st.st_mode & S_ISVTX);
}

static int init_trash_root(const char *trash_root, char **files_dir, char **info_dir) {
    char files_path[PATH_MAX];
    char info_path[PATH_MAX];

    if (snprintf(files_path, sizeof(files_path), "%s/files", trash_root) >= (int)sizeof(files_path) ||
        snprintf(info_path, sizeof(info_path), "%s/info", trash_root) >= (int)sizeof(info_path)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    if (ensure_user_trash_dir(trash_root) != 0 ||
        ensure_user_trash_dir(files_path) != 0 ||
        ensure_user_trash_dir(info_path) != 0) {
        return -1;
    }

    *files_dir = strdup(files_path);
    *info_dir = strdup(info_path);
    if (!*files_dir || !*info_dir) {
        free(*files_dir);
        free(*info_dir);
        *files_dir = NULL;
        *info_dir = NULL;
        errno = ENOMEM;
        return -1;
    }
    return 0;
}

static int make_volume_trash(const char *mountpoint, char **files_dir, char **info_dir) {
    char shared_dir[PATH_MAX];
    char candidate[PATH_MAX];
    uid_t uid = getuid();
    int shared_errno = 0;

    /* Try shared sticky-bit directory: <mount>/.Trash/<uid> */
    if (snprintf(shared_dir, sizeof(shared_dir), "%s/.Trash", mountpoint) < (int)sizeof(shared_dir) &&
        is_valid_shared_trash_admin_dir(shared_dir)) {
        if (snprintf(candidate, sizeof(candidate), "%s/%lu", shared_dir, (unsigned long)uid) < (int)sizeof(candidate)) {
            if (init_trash_root(candidate, files_dir, info_dir) == 0) {
                return 0;
            }
            shared_errno = errno;
        }
    }

    /* Fall back to per-user topdir: <mount>/.Trash-<uid> */
    if (snprintf(candidate, sizeof(candidate), "%s/.Trash-%lu", mountpoint, (unsigned long)uid) >= (int)sizeof(candidate)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (init_trash_root(candidate, files_dir, info_dir) == 0) {
        return 0;
    }

    /* Keep the most informative permission/read-only errno */
    if (errno == 0 && shared_errno != 0) errno = shared_errno;
    return -1;
}

int get_trash_dirs_for_path(const char *source_path, char **files_dir, char **info_dir, char **mount_root) {
    char *home_files = NULL, *home_info = NULL;
    char *parent_real = NULL;
    char mountpoint[PATH_MAX];
    struct stat src_parent_st, home_st;

    if (!source_path || !files_dir || !info_dir) {
        errno = EINVAL;
        return -1;
    }
    *files_dir = NULL;
    *info_dir = NULL;
    if (mount_root) *mount_root = NULL;

    home_files = get_home_trash_files_dir();
    home_info = get_home_trash_info_dir();
    if (!home_files || !home_info) {
        free(home_files);
        free(home_info);
        return -1;
    }

    parent_real = resolve_parent_dir(source_path);
    if (parent_real &&
        stat(parent_real, &src_parent_st) == 0 &&
        stat(home_files, &home_st) == 0 &&
        src_parent_st.st_dev != home_st.st_dev &&
        find_mountpoint(parent_real, mountpoint, sizeof(mountpoint)) == 0 &&
        strcmp(mountpoint, "/") != 0) {

        /* External/separate mount: NEVER fall back to home trash on error. */
        char *v_files = NULL, *v_info = NULL;
        int ok = make_volume_trash(mountpoint, &v_files, &v_info);
        int saved_errno = errno;

        free(home_files);
        free(home_info);
        free(parent_real);

        if (ok != 0) {
            fprintf(stderr, "Can't use 'trashbhuwan' on mount '%s': %s\n",
                    mountpoint, strerror(saved_errno));
            errno = saved_errno;
            return -1;
        }

        *files_dir = v_files;
        *info_dir = v_info;
        if (mount_root) *mount_root = strdup(mountpoint);
        return 0;
    }

    free(parent_real);
    *files_dir = home_files;
    *info_dir = home_info;
    return 0;
}

#endif

