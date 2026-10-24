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
	// cloudIST <SERVERS> <RAM> <DISK> <CPU> <INPUT_DIR>
	DataCenter dc;
	datacenter_init(&dc); // inicializa o datacenter, definindo os valores iniciais para os campos da struct DataCenter

	if (argc != 6) { // needs to receive 5 arguments + cloudIST (argc != 6)
    fprintf(stderr, "Usage: %s <servers> <ram> <disk> <cpus> <input_dir>\n", argv[0]);
    return 1;
  }

	size_t servers;
	size_t ram;
	size_t disk;
	double cpu;
	char input_dir[MAX_PATH_SIZE];

	if (parse_size_t_arg(argv[1], &servers) != 0 || 
			parse_size_t_arg(argv[2], &ram) != 0 ||
			parse_size_t_arg(argv[3], &disk) != 0 ||
			parse_double_arg(argv[4], &cpu) != 0 ||
			parse_string_arg(argv[5], input_dir, MAX_PATH_SIZE) != 0) {
		fprintf(stderr, "Invalid command line arguments.\n"); 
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
		//escrever depois do '\0' , precisamos disto
		strcat(path, "/");
		strcat(path, files[i]->d_name);
		int fd = open(path, O_RDONLY);

		//verifies if the file was opened successfully
		if (fd < 0){
			fprintf(stderr, "Failed to open input file %s\n", path);
			continue;
		}

		// agora temos que ler o conteúdo do ficheiro para o switch

		int done = 0;
		while(!done){
			collect_children(&dc); // reads the file and collects commands, ignoring empty lines and comments
			switch (get_next_command(fd)){
				case CMD_DEFINE: {
					VMType vmtype;

					if (parse_define(fd, &vmtype) != 0) {
						fprintf(stderr, "Invalid define command. See H (help) for usage.\n");
						continue;
					}

					if(datacenter_define_VM(&dc, &vmtype) != 0){
						fprintf(stderr, "Failed to define VM.\n");
						continue;
					}

					printf("VM successfully defined!\n");

					break;
				}

				case CMD_RESERVE: {
					Reservation reservation = {0};

					size_t num_items = parse_reserve(fd, &reservation, MAX_RESERVATIONS_ITEMS);

					if (num_items == 0) {
						fprintf(stderr, "Invalid reserve command. See H (help) for usage.\n");
						continue;
					}

					if (datacenter_reserve(&dc, &reservation) != 0) {
						fprintf(stderr, "Failed to reserve VMs.\n");
						continue;
					}

					printf("Reservation made successfully!\n");

					break;
				}

				case CMD_EXECUTE: {
					char id[MAX_STRING_SIZE];

					if(parse_execute(fd, id) != 0){
						fprintf(stderr, "Invalid execute command. See H (help) for usage.\n");
						continue;
					}

					if (datacenter_execute(&dc, id) != 0) {
						fprintf(stderr, "Failed to execute reservation.\n");
						continue;
					}

					printf("Started reservation execution!\n");

					break;
				}

				case CMD_LIST:
					if (datacenter_list(&dc) != 0) {
						fprintf(stderr, "Failed to list VMs.\n");
						continue;
					}

					break;

				case CMD_WAIT: {
					unsigned int delay;

					if(parse_wait(fd, &delay) != 0){
						fprintf(stderr, "Invalid wait command. See H (help) for usage.\n");
						continue;
					}

					datacenter_wait(delay);
					break;
				}

				case CMD_INVALID:
					fprintf(stderr, "Invalid Command. See H (help) for usage.\n");
					break;

				case CMD_HELP:	
					printf(
						"Spaces between arguments are allowed, but not after command end.\n"
						"Available commands:\n"
						" D <VM_TYPE_ID> <INPUT_FOLDER> <EXECUTABLE_PATH> <RAM_NEEDED> <DISK_NEEDED> <VCPU_NEEDED_COUNT>\n"
						" R <RESERVATION_ID> [<VM_TYPE_ID> <COUNT> <SERVER_ID>]+\n"
						" A <RESERVATION_ID>\n"
						" L\n"
						" E <DELAY_MS>\n"
						" H\n"
					);
					break;

				case CMD_EMPTY:
					break;

				case EOC:
					done = 1;
					/* datacenter_destroy(&dc); destroy the datacenter and free all allocated memory */
					// questão: deixamos o destroy aqui ou no final do main?
					break;
					
			}	
    	}
		close(fd);
	}

	free_input_files(files, num_files); // acrescentámos esta função para dar free dos ficheiros lidos do input_dir
	int status;
	pid_t pid;
	while ((pid = wait(&status)) > 0)
		treatChild(&dc, pid);

	datacenter_destroy(&dc);
	return 0;
}