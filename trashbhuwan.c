//<------------------------------CLI Application for managing TRASH wrtitten in 'C'------------------------------------>
// author : @tribhuwan-kumar
// email : trashbhuwan@proton.me
//<-------------------------------------------------------------------------------------------------------------------->
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if __linux__
    #include <libgen.h>
    #include <dirent.h>
    #include <unistd.h>
    #include "src/linux/headers.h"
    #include "src/linux/ascii.h"
#endif

#ifdef _WIN32
    #include <io.h>
    #include <windows.h>
    #include <sys/stat.h>
    #include "src/windows/headers.h"
#endif

int main(int argc, char *argv[]) {
    #if __linux__
        const char* username = get_user_name();
        char* trashFilesDir = get_home_trash_files_dir();
        char* trashInfoDir = get_home_trash_info_dir();

        if (username == NULL || trashFilesDir == NULL || trashInfoDir == NULL) {
            perror("Something went wrong");
        }
    #endif

    // No arguementS
    if (argc == 1) {
        #if __linux__
            fwrite(ascii_linux, 1, ascii_linux_len, stdout);
        #endif
        
        #ifdef _WIN32
            const char ascii_win[] = {
                #embed "./tests/ascii"
                , 0
            };

            SetConsoleOutputCP(CP_UTF8);
            printf("%s\n", ascii_win);
        #endif
    }

    // List
    else if (argc == 2 && (strcmp(argv[1], "--list") == 0 || strcmp(argv[1], "-ls") == 0 )) {
        #if __linux__
            list_all_trashed_files();
        #endif
        
        #ifdef _WIN32
            list_recycle_bin();
        #endif
    } 
    
    // Put
    else if (argc >= 2 && (strcmp(argv[1], "--put") == 0 || strcmp(argv[1], "-p") == 0 )) { 
        if (argc == 2) {
            printf("No input files were provided!!\n");
        }
        #if __linux__
            for (int i = 2; i < argc; i++) {
                put_file_to_trash(argv[i]);
            }
        #endif
        #ifdef _WIN32
            for (int i = 2; i < argc; i++) {
                char *fileName = argv[i];
                if (_access(fileName, 0) == 0) {
                    put_file(fileName);
                } else {
                    fprintf(stderr, "'%s' doesn't exist!!\n", fileName);
                };
            }
        #endif
    } 
    
    // Delete
    else if (argc >= 2 && (strcmp(argv[1], "--delete") == 0 || strcmp(argv[1], "-dl") == 0 )) {
        if (argc == 2) {
            printf("No input files were provided!!\n");
        }
        #if __linux__
            for (int i = 2; i < argc; i++) {
                char *fileNames = argv[i];
                delete_trashed_file(fileNames);
            }
        #endif
        #ifdef _WIN32
            for (int i = 2; i < argc; i++) {
                char *fileName = argv[i];
                delete_file(fileName);
            }
        #endif
    } 
    
    // Restore
    else if (argc >= 2 && (strcmp(argv[1], "--restore") == 0 || strcmp(argv[1], "-r") == 0 )) {
        if (argc == 2) {
            printf("No input files were provided!!\n");
        }
        #if __linux__
            for (int i = 2; i < argc; i++) {
                char *fileNames = argv[i];
                restore_trashed_file(fileNames);
            }
        #endif
        #ifdef _WIN32
            for (int i = 2; i < argc; i++) {
                char *fileName = argv[i];
                restore_file(fileName);
            }
        #endif
    } 

    // Restore to specific destination
    else if (argc >= 2 && (strcmp(argv[1], "--restore-destination") == 0 || strcmp(argv[1], "-rd") == 0 )) {
        if (argc == 2) {
            printf("No input files were provided!!\n");
        }
        else if (argc == 3) {
            printf("Please specify a destination directory!!\n");
        }
        #if __linux__
            char *destPath = get_absolute_path(argv[argc - 1]);
            if (destPath != NULL) {
                for (int i = 2; i < argc - 1; i++) {
                    char *fileNames = argv[i];
                    restore_trashed_file_on_dest(fileNames, destPath);
                }
            }
            free(destPath);
        #endif
        #ifdef _WIN32
            if ((argc > 3) && (argv[argc - 1] != NULL)) {
                char *dir = argv[argc - 1];
                struct _stat info;
                if (_access(dir, 0) == 0) {
                    if ((_stat(dir, &info) == 0) && (info.st_mode & _S_IFDIR)) {
                        for (int i = 2; i < argc - 1; i++) {
                            char *fileNames = argv[i];
                            restore_file_to_dest(fileNames, dir);
                        }
                    } else {
                        printf("Specified path '%s' is not a directory!!\n", dir);
                    }
                } else {
                    printf("Specified destination directory '%s' doesn't exist!!\n", dir);
                }
            }
        #endif
    } 

    // Empty trash
    else if ((argc == 2 && strcmp(argv[1], "--empty") == 0) || (strcmp(argv[1], "-em") == 0)) {
        #if __linux__
            empty_all_trash();
        #endif
        #ifdef _WIN32
            empty_recycle_bin();
        #endif
    } 

    // help
    else if (strcmp(argv[1], "-h") == 0) {
        printf("Usage: trashbhuwan --put [FILE] [DIRECTORY]\n"
               "Try 'trashbhuwan --help' for more information\n");
    } 

    // this is also help
    else if (strcmp(argv[1], "--help") == 0) {
        printf("Usage: trashbhuwan [OPTION] [FILE]...\n"
               "Trashing & Restoring files\n\n"
               "Usage: trashbhuwan --put [FILE] [DIRECTORY]\n"
               "Puts file and directory in trash\n\n"
               "Available flags:\n"
               "    -p,  --put              <file> <dir>                Put files & directories in trash\n"
               "    -r,  --restore          <file> <dir>                Restore files & directories from trash\n"
               "    -rd, --restore-dest     <file> <dir> [destination]  Restore files & directories to specific destination\n"
               "    -ls, --list             <file> <dir>                List trashed files & directories along with disk usage\n"
               "    -dl, --delete           <file> <dir>                Individually Delete trashed files & directories\n"
               "    -em, --empty                                        Empty the trash\n"
               "\nReport bugs to: <https://github.com/tribhuwan-kumar/trashbhuwan/issues>\n"
               "'trashbhuwan' home page: <https://github.com/tribhuwan-kumar/trashbhuwan>\n"
               "General more help: <https://github.com/tribhuwan-kumar/trashbhuwan#introduction>\n");
    }

    // when passing invalid options
    else {
        printf("Invalid option: %s\n", argv[1]);
        printf("Usage: [--list|-ls] [--put|-p] [--restore|-r] [--delete|-dl] [--empty|-em] [FILE]...[DIRECTORY]\n"
               "Try 'trashbhuwan --help' for more information\n");
    }
    #if __linux__
        free(trashInfoDir);
        free(trashFilesDir);
    #endif
    return 0;
}

