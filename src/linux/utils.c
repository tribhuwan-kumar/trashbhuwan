#if __linux__
#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700

#include <pwd.h>
#include <errno.h>
#include <libgen.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>
#include <libgen.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdint.h>

#include "./headers.h"

// Decode
static int is_unreserved_path_char(unsigned char c) {
    return (c >= 'A' && c <= 'Z') ||
        (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9') ||
        c == '-' || c == '_' || c == '.' || c == '~' || c == '/';
}

static int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

int percent_decode_path(const char *in, char *out, size_t out_sz) {
    if (!in || !out || out_sz == 0) return -1;
    size_t w = 0;
    for (size_t i = 0; in[i] != '\0'; i++) {
        if (w + 1 >= out_sz) return -1;
        if (in[i] == '%' && in[i + 1] != '\0' && in[i + 2] != '\0') {
            int hi = hex_val(in[i + 1]);
            int lo = hex_val(in[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out[w++] = (char)((hi << 4) | lo);
                i += 2;
                continue;
            }
        }
        out[w++] = in[i];
    }
    out[w] = '\0';
    return 0;
}

char *percent_encode_path(const char *path) {
    if (!path) return NULL;
    size_t len = strlen(path);
    /* Worst case: every byte becomes %XX (3 bytes) + NUL */
    if (len > (SIZE_MAX - 1) / 3) return NULL;

    char *out = malloc(len * 3 + 1);
    if (!out) return NULL;

    static const char hex[] = "0123456789ABCDEF";
    char *w = out;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)path[i];
        if (is_unreserved_path_char(c)) {
            *w++ = (char)c;
        } else {
            *w++ = '%';
            *w++ = hex[(c >> 4) & 0x0F];
            *w++ = hex[c & 0x0F];
        }
    }
    *w = '\0';
    return out;
}

static int mkdir_if_missing(const char *path) {
    if (mkdir(path, 0700) == 0) {
        return 0;
    }
    if (errno == EEXIST) {
        struct stat st;
        return stat(path, &st) == 0 && S_ISDIR(st.st_mode) ? 0 : -1;
    }
    return -1;
}

static int mkdir_parents(const char *path) {
    char copy[PATH_MAX];
    char *p;

    if (snprintf(copy, sizeof(copy), "%s", path) >= (int)sizeof(copy)) {
        return -1;
    }

    for (p = copy + 1; *p; p++) {
        if (*p != '/') {
            continue;
        }

        *p = '\0';
        if (mkdir_if_missing(copy) != 0) {
            return -1;
        }
        *p = '/';
    }

    return mkdir_if_missing(copy);
}

static char *create_subdir(const char *base, const char *subdir) {
    char *path = malloc(PATH_MAX);
    int n;

    if (path == NULL) {
        return NULL;
    }

    n = snprintf(path, PATH_MAX, "%s/%s", base, subdir);
    if (n < 0 || n >= PATH_MAX) {
        free(path);
        return NULL;
    }

    if (mkdir_parents(path) != 0) {
        fprintf(stderr, "Failed to create trash %s directory: %s\n", subdir, strerror(errno));
        free(path);
        return NULL;
    }

    return path;
}

int is_directory_empty(const char *path) {
    DIR *dir = opendir(path);
    if (dir == NULL) {
        perror("Error opening directory");
        exit(EXIT_FAILURE);
    }
    struct dirent *entry;
    int isEmpty = 1;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        isEmpty = 0;
        break;
    }
    closedir(dir);
    return isEmpty;
}

const char* get_user_name() {
    const char *username = getenv("LOGNAME");
    if (username == NULL) {
        username = getenv("USER");
        if (username == NULL) {
            perror("Couldn't get the Username");
            return NULL;
        }
    }
    return username;
}

char* get_path(const char* base, const char* suffix){
    const char* username = get_user_name();
    if (username == NULL) {
        return NULL;
    }
    size_t pathSize = strlen(base) + strlen(username) + strlen(suffix) + 1;
    char* path = (char*)malloc(pathSize);
    if (path == NULL) {
        perror("Memory allocation error in 'getPath()'");
        free(path);
        exit(EXIT_FAILURE);
    }
    snprintf(path, pathSize, "%s%s%s", base, username, suffix);
    return path;
}

char* get_absolute_path(const char* relPath) {
    char* absPath = malloc(PATH_MAX);
    if (absPath == NULL) {
        perror("Memory allocation failed in 'getAbsolutePath()'");
        exit(EXIT_FAILURE);
    }
    if (relPath[0] == '/') {
        strcpy(absPath, relPath);
    } 
    else {
        char cwd[PATH_MAX];
        if (getcwd(cwd, sizeof(cwd)) == NULL) {
            perror("Failed to get current working directory");
            free(absPath);
            exit(EXIT_FAILURE);
        }
        snprintf(absPath, PATH_MAX, "%s/%s", cwd, relPath);
    }
    return absPath;
}

// Create trash base dir
static char *get_home_trash_base_dir(void) {
    const char *xdg = getenv("XDG_DATA_HOME");
    char *base = malloc(PATH_MAX);
    int n;

    if (base == NULL) {
        return NULL;
    }

    if (xdg && xdg[0] == '/') {
        size_t len = strlen(xdg);
        while (len > 1 && xdg[len - 1] == '/') {
            len--;
        }
        n = snprintf(base, PATH_MAX, "%.*s/Trash", (int)len, xdg);
    } else {
        const char *home = getenv("HOME");

        if (home == NULL || home[0] != '/') {
            struct passwd *pw = getpwuid(getuid());
            home = (pw && pw->pw_dir && pw->pw_dir[0] == '/') ? pw->pw_dir : NULL;
        }
        if (home == NULL) {
            free(base);
            return NULL;
        }

        size_t len = strlen(home);
        while (len > 1 && home[len - 1] == '/') {
            len--;
        }
        n = snprintf(base, PATH_MAX, "%.*s/.local/share/Trash", (int)len, home);
    }

    if (n < 0 || n >= PATH_MAX) {
        free(base);
        return NULL;
    }

    return base;
}

// $XDG_DATA_HOME/Trash/files
char *get_home_trash_files_dir(void) {
    char *base = get_home_trash_base_dir();
    char *files;
    char *info;

    if (base == NULL) {
        return NULL;
    }

    files = create_subdir(base, "files");
    info = create_subdir(base, "info");
    free(base);

    if (files == NULL || info == NULL) {
        free(files);
        free(info);
        return NULL;
    }

    free(info);
    return files;
}

// $XDG_DATA_HOME/Trash/info
char *get_home_trash_info_dir(void) {
    char *base = get_home_trash_base_dir();
    char *info;

    if (base == NULL) {
        return NULL;
    }

    info = create_subdir(base, "info");
    free(base);

    return info;
}

static int volume_trash_make_dir(const char *path) {
    struct stat st;

    if (mkdir(path, 0700) != 0 && errno != EEXIST) {
        return -1;
    }

    /* Do not follow symlinks or use a directory owned by another user. */
    if (lstat(path, &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != getuid()) {
        errno = EPERM;
        return -1;
    }

    if ((st.st_mode & 0777) != 0700 && chmod(path, 0700) != 0) {
        return -1;
    }

    return 0;
}

static void decode_mount_field(char *field) {
    char *read = field;
    char *write = field;

    while (*read != '\0') {
        if (read[0] == '\\' &&
            read[1] >= '0' && read[1] <= '7' &&
            read[2] >= '0' && read[2] <= '7' &&
            read[3] >= '0' && read[3] <= '7') {
            *write++ = (char)(((read[1] - '0') << 6) |
                              ((read[2] - '0') << 3) |
                              (read[3] - '0'));
            read += 4;
        } else {
            *write++ = *read++;
        }
    }

    *write = '\0';
}


static int path_is_under_mount(const char *path, const char *mountpoint) {
    size_t length = strlen(mountpoint);

    if (length == 1 && mountpoint[0] == '/') {
        return path[0] == '/';
    }

    return strncmp(path, mountpoint, length) == 0 &&
           (path[length] == '\0' || path[length] == '/');
}

int find_mountpoint(const char *path, char *result, size_t result_size) {
    FILE *mountinfo = fopen("/proc/self/mountinfo", "r");
    char *line = NULL;
    size_t line_size = 0;
    size_t best_length = 0;
    int found = 0;

    if (mountinfo == NULL) {
        return -1;
    }

    while (getline(&line, &line_size, mountinfo) != -1) {
        char *saveptr = NULL;
        char *field = strtok_r(line, " ", &saveptr);
        int field_index = 0;
        char *mountpoint = NULL;

        while (field != NULL) {
            if (field_index == 4) {
                mountpoint = field;
                break;
            }
            field = strtok_r(NULL, " ", &saveptr);
            field_index++;
        }

        if (mountpoint == NULL) {
            continue;
        }

        mountpoint[strcspn(mountpoint, "\n")] = '\0';
        decode_mount_field(mountpoint);

        size_t length = strlen(mountpoint);
        if (length > best_length && path_is_under_mount(path, mountpoint)) {
            if (length >= result_size) {
                continue;
            }

            memcpy(result, mountpoint, length + 1);
            best_length = length;
            found = 1;
        }
    }

    free(line);
    fclose(mountinfo);
    return found ? 0 : -1;
}

static int make_volume_trash(const char *mountpoint, char **files_dir, char **info_dir) {
    char trash_root[PATH_MAX];
    char files_path[PATH_MAX];
    char info_path[PATH_MAX];
    int written;

    written = snprintf(trash_root, sizeof(trash_root), "%s/.Trash-%lu", mountpoint, (unsigned long)getuid());
    if (written < 0 || (size_t)written >= sizeof(trash_root)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    written = snprintf(files_path, sizeof(files_path), "%s/files", trash_root);
    if (written < 0 || (size_t)written >= sizeof(files_path)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    written = snprintf(info_path, sizeof(info_path), "%s/info", trash_root);
    if (written < 0 || (size_t)written >= sizeof(info_path)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    if (volume_trash_make_dir(trash_root) != 0 ||
        volume_trash_make_dir(files_path) != 0 ||
        volume_trash_make_dir(info_path) != 0) {
        return -1;
    }

    *files_dir = strdup(files_path);
    *info_dir = strdup(info_path);
    if (*files_dir == NULL || *info_dir == NULL) {
        free(*files_dir);
        free(*info_dir);
        *files_dir = NULL;
        *info_dir = NULL;
        return -1;
    }

    return 0;
}

static int is_valid_existing_dir(const char *path) {
    struct stat st;
    return lstat(path, &st) == 0 && S_ISDIR(st.st_mode) && st.st_uid == getuid();
}

char *resolve_parent_dir(const char *path) {
    char *copy = strdup(path);
    if (!copy) return NULL;
    char *parent = dirname(copy);
    char *resolved = realpath(parent, NULL);
    free(copy);
    return resolved;
}

static int push_location(TrashLocation **arr, size_t *count, size_t *cap, const char *mountpoint, const char *files_dir, const char *info_dir, int is_home) {
    for (size_t i = 0; i < *count; i++) {
        if (strcmp((*arr)[i].files_dir, files_dir) == 0) {
            return 0;                                           /* already added */
        }
    }
    if (*count == *cap) {
        size_t new_cap = (*cap == 0) ? 4 : (*cap * 2);
        TrashLocation *tmp = realloc(*arr, new_cap * sizeof(*tmp));
        if (!tmp) return -1;
        *arr = tmp;
        *cap = new_cap;
    }
    TrashLocation *loc = &(*arr)[*count];
    loc->mountpoint = mountpoint ? strdup(mountpoint) : NULL;
    loc->files_dir = strdup(files_dir);
    loc->info_dir = strdup(info_dir);
    loc->is_home = is_home;
    if (!loc->files_dir || !loc->info_dir || (mountpoint && !loc->mountpoint)) {
        free(loc->mountpoint);
        free(loc->files_dir);
        free(loc->info_dir);
        return -1;
    }
    (*count)++;
    return 0;
}

int collect_trash_locations(TrashLocation **out, size_t *count) {
    *out = NULL;
    *count = 0;
    size_t cap = 0;

    char *home_files = get_home_trash_files_dir();
    char *home_info = get_home_trash_info_dir();
    if (!home_files || !home_info) {
        free(home_files);
        free(home_info);
        return -1;
    }
    push_location(out, count, &cap, NULL, home_files, home_info, 1);
    free(home_files);
    free(home_info);

    FILE *mountinfo = fopen("/proc/self/mountinfo", "r");
    if (!mountinfo) return 0;                                   /* still have home trash */

    char *line = NULL;
    size_t line_size = 0;
    uid_t uid = getuid();

    while (getline(&line, &line_size, mountinfo) != -1) {
        char *saveptr = NULL;
        char *field = strtok_r(line, " ", &saveptr);
        int idx = 0;
        char *mp = NULL;
        while (field) {
            if (idx == 4) { mp = field; break; }
            field = strtok_r(NULL, " ", &saveptr);
            idx++;
        }
        if (!mp) continue;

        mp[strcspn(mp, "\n")] = '\0';
        decode_mount_field(mp);
        if (strcmp(mp, "/") == 0) continue;

        char root[PATH_MAX], files[PATH_MAX], info[PATH_MAX];
        char shared[PATH_MAX];
        /* Shared sticky-bit trash: <mount>/.Trash/<uid> */
        if (snprintf(shared, sizeof(shared), "%s/.Trash", mp) < (int)sizeof(shared) &&
            is_valid_shared_trash_admin_dir(shared) &&
            snprintf(root, sizeof(root), "%s/%lu", shared, (unsigned long)uid) < (int)sizeof(root) &&
            snprintf(files, sizeof(files), "%s/files", root) < (int)sizeof(files) &&
            snprintf(info, sizeof(info), "%s/info", root) < (int)sizeof(info) &&
            is_valid_existing_dir(root) &&
            is_valid_existing_dir(files) &&
            is_valid_existing_dir(info)) {
            push_location(out, count, &cap, mp, files, info, 0);
        }

        /* Per-user topdir trash: <mount>/.Trash-<uid> */
        if (snprintf(root, sizeof(root), "%s/.Trash-%lu", mp, (unsigned long)uid) < (int)sizeof(root) &&
            snprintf(files, sizeof(files), "%s/files", root) < (int)sizeof(files) &&
            snprintf(info, sizeof(info), "%s/info", root) < (int)sizeof(info) &&
            is_valid_existing_dir(root) &&
            is_valid_existing_dir(files) &&
            is_valid_existing_dir(info)) {
            push_location(out, count, &cap, mp, files, info, 0);
        }
    }

    free(line);
    fclose(mountinfo);
    return 0;
}

void free_trash_locations(TrashLocation *locs, size_t count) {
    for (size_t i = 0; i < count; i++) {
        free(locs[i].mountpoint);
        free(locs[i].files_dir);
        free(locs[i].info_dir);
    }
    free(locs);
}

#endif

