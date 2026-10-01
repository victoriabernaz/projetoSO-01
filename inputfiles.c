#include "inputfiles.h"
#include "datacenter.h"

#include <dirent.h>
#include <errno.h>

int read_input_files(const char *input_dir, DataCenter *dc){
    DIR *dirp = opendir(input_dir);
    struct dirent *dp;
    dirp = opendir(input_dir);
    if (dirp == NULL){
        errMsg("opendir failed on '%s'", input_dir);
        return 1;
    }

    struct dirent *files[] = NULL;
    int i = 0;
    while(1){
        errno = 0;
        dp = readdir(dirp);
        if (dp == NULL) break;
        if (strcmp(dp->d_name, ".") == 0 || strcmp(dp->d_name, "..") == 0) continue;
        if (valid_extension(dp->d_name) != 0) continue;
        files[i] = dp;
        i++;
    }

    organize_files(files, i);
    return 0;
}

int valid_extension(const char *fname){
    if (strlen(fname) < 5 || strcmp(fname + strlen(fname) - 5, ".conf") != 0){
        return 1;
    }
    return 0;
}

int organize_files(struct dirent *files, int num_files){
    /* Implementation for organizing files */
    return 0;
}