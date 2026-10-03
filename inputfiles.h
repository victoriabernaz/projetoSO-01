#ifndef INPUTFILES_H
#define INPUTFILES_H

#include <dirent.h>

/**
 * Reads all valid configuration files from the specified directory.
 * 
 * @param input_dir The directory containing the input files.
 * 
 * @return 0 on success, 1 on failure.
 */
int read_input_files(const char *input_dir); // ver se separamos em pedacinhos mais pequenos

#endif // INPUTFILES_H