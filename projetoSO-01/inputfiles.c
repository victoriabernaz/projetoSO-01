#include "inputfiles.h"
#include "datacenter.h"

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static int valid_extension(const char *fname);
static int compare_dirent(const void *a, const void *b);
static int organize_files(struct dirent **files, int num_files);

/* convém entretanto encurtar read_input_files() */

/**
 * Reads all valid configuration files from the specified directory.
 * 
 * @param input_dir The directory containing the input files.
 * 
 * @return 0 on success, 1 on failure.
 */
struct dirent **read_input_files(const char *input_dir, int *num_files){
    DIR *dirp = opendir(input_dir);
    struct dirent *dp; 
    struct dirent **files = NULL; // files is an array of pointers to struct dirent
    int i = 0;
    int capacity = 0;

    if (dirp == NULL){
        /* the directory is not accessible*/
        fprintf(stderr, "opendir failed on '%s'\n", input_dir);
        return NULL;
    }

    while(1){
        errno = 0;
        dp = readdir(dirp);
        if (dp == NULL) break;
        if (strcmp(dp->d_name, ".") == 0 || strcmp(dp->d_name, "..") == 0) continue;
        if (valid_extension(dp->d_name) != 0) continue;

        if (i == capacity){
            /* If the array is full, doubles the capacity*/
            capacity = capacity ? capacity * 2 : 16;
            struct dirent **temporary = realloc(files, (size_t)capacity * sizeof(struct dirent *));
            if (temporary == NULL) goto fail;
            files = temporary;
        }
        
        /* copy the entry because dp might be overwritten */
        files[i] = malloc(sizeof(struct dirent));
        if (files[i] == NULL) goto fail;
        memcpy(files[i], dp, sizeof(struct dirent));
        i++;
    }

    if (errno != 0){
        /* readdir failed */
        fprintf(stderr, "readdir failed on '%s'\n", input_dir);
        goto fail;
    }

    closedir(dirp);
    dirp = NULL;

    if (i > 0 && organize_files(files, i) != 0){
        fprintf(stderr, "Failed to organize files\n");
        goto fail;
    }

    *num_files = i;
    return files;

    fail:
        fprintf(stderr, "Failed to read input files from '%s'\n", input_dir);
        if (dirp != NULL) closedir(dirp);
        for (int j = 0; j < i; j++) free(files[j]);
        free(files);
        *num_files = 0;
        return NULL;
}

void free_input_files(struct dirent **files, int num_files){
    if (files == NULL) return;
    for (int i = 0; i < num_files; i++) free(files[i]);
    free(files);
}

/**
 * Checks if the file name has the extension ".conf".
 * 
 * @param fname The file name to check.
 * 
 * @return 0 if the file extension is ".conf".
 * @return 1 if otherwise.
 */
static int valid_extension(const char *fname){
    /* Checks if the file name has the extension ".conf" */
    if (strlen(fname) < 5 || strcmp(fname + strlen(fname) - 5, ".conf") != 0){
        return 1;
    }
    return 0;
}

/**
 * Compares two directory entries by their names.
 * 
 * @param a Pointer to the first directory entry.
 * @param b Pointer to the second directory entry.
 * 
 * @return A negative number if a is less than b.
 * @return 0 if a is equal to b.
 * @return A positive number if a is greater than b.
 */
static int compare_dirent(const void *a, const void *b) {
    /* Compares two directory entries by their names */
    const struct dirent *dirent_a = *(const struct dirent * const *)a;
    const struct dirent *dirent_b = *(const struct dirent * const *)b;
    return strcmp(dirent_a->d_name, dirent_b->d_name);
}

/**
 * Organizes the files in alphabetical order.
 * 
 * @param files Array of file pointers to organize.
 * @param num_files Number of files to organize.
 * 
 * @return 0 on success.
 * @return 1 on error.
 */
static int organize_files(struct dirent **files, int num_files){
    /* uses quicksort to organize the files */
    if (files == NULL || num_files <= 0) return 1;

    qsort(files, (size_t)num_files, sizeof(struct dirent *), compare_dirent);
    return 0;
}