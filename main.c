#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>

#include "parser.h"
#include "datacenter.h"
#include "constants.h"
#include "inputfiles.h"

int main(int argc, char **argv){
	// cloudIST <SERVERS> <RAM> <DISK> <CPU> <INPUT_DIR> <MAX_THREADS>
	DataCenter dc;
	datacenter_init(&dc); // inicializa o datacenter, definindo os valores iniciais para os campos da struct DataCenter

	if (argc != 7) { // needs to receive 6 arguments + cloudIST (argc != 7)
    fprintf(stderr, "Usage: %s <servers> <ram> <disk> <cpus> <input_dir> <max_threads>\n", argv[0]);
    return 1;
  }

	size_t servers;
	size_t ram;
	size_t disk;
	double cpu;
	char input_dir[MAX_PATH_SIZE];
	size_t max_threads;

	if (parse_size_t_arg(argv[1], &servers) != 0 || 
			parse_size_t_arg(argv[2], &ram) != 0 ||
			parse_size_t_arg(argv[3], &disk) != 0 ||
			parse_double_arg(argv[4], &cpu) != 0 ||
			parse_string_arg(argv[5], input_dir, MAX_PATH_SIZE) != 0 ||
			parse_size_t_arg(argv[6], &max_threads) != 0 || max_threads == 0) {
		fprintf(stderr, "Invalid command line arguments.\n"); 
		datacenter_destroy(&dc);
		return 1;
	}

	/* printf("the input dir is: %s\n", input_dir); //test */
	int num_files = 0;
	struct dirent **files = read_input_files(input_dir, &num_files); // creates an array of pointers to struct dirent, each representing a valid configuration file in the input directory
	if(num_files == 0 || files == NULL){
		fprintf(stderr, "Failed to read input files.\n");
		return 1;
	}

	Resources resources = {
    .ram = ram,
    .disk = disk,
    .cpu = cpu
	};

	if(datacenter_configure(&dc, servers, &resources) != 0){
		fprintf(stderr, "Failed to configure Data Center.\n");
		return 1;
	}

	for (int i = 0; i < num_files; i++){
		// abre um ficheiro e procura uma linha de comando que não seja vazia ou comece por #
		// guarda o fd desse ficheiro com a linha válida e passa para o switch
		char path[MAX_PATH_SIZE];
		// size_t: tamanho em bytes
		size_t dir_len = strlen(input_dir);
		size_t name_len = strlen(files[i]->d_name);

		//verifies if the path is too long  
		if(dir_len+name_len + 2 > sizeof(path)){ // +2 because we need to add '/' and '\0' to the path
			fprintf(stderr, "Path too long\n");
			continue;
		}
		strcpy(path, input_dir);
		strcat(path, "/");
		strcat(path, files[i]->d_name);
		process_file(&dc, path);
	}

	free_input_files(files, num_files); // acrescentámos esta função para dar free dos ficheiros lidos do input_dir
	int status;
	pid_t pid;
	while ((pid = wait(&status)) > 0)
		treatChild(&dc, pid);

	datacenter_destroy(&dc);
	return 0;
}