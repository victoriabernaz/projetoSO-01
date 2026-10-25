#ifndef INPUTFILES_H
#define INPUTFILES_H

#include <dirent.h>

struct dirent **read_input_files(const char *input_dir, int *num_files); // ver se separamos em pedacinhos mais pequenos

void free_input_files(struct dirent **files, int num_files);

#endif // INPUTFILES_H