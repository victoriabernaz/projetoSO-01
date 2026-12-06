#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <pthread.h>
#include <sys/stat.h>

#include "parser.h"
#include "datacenter.h"
#include "constants.h"
#include "inputfiles.h"
#include "datacenter_utils.h"

// criar um nome fixo para o pipe para garantir que funciona e depois escalar

/* typedef struct {
	DataCenter *dc;
	struct dirent **files;
	int num_files;
	const char *input_dir;
	int *next;                  // próximo ficheiro por processar (partilhado)
	pthread_mutex_t *next_lock; // protege o next
} ThreadData;

static void *thread(void *arg) {
	ThreadData *a = arg;

	for (;;) {
		pthread_mutex_lock(a->next_lock);
		int i = (*a->next)++;
		pthread_mutex_unlock(a->next_lock);

		if (i >= a->num_files)
			break;

		char path[MAX_PATH_SIZE];
		int n = snprintf(path, sizeof(path), "%s/%s", a->input_dir, a->files[i]->d_name);
		if (n >= (int)sizeof(path)) {
			fprintf(stderr, "Path too long\n");
			continue;
		}

		process_file(a->dc, path);
	}
	return NULL;
} */

int main(int argc, char **argv){
	// cloudIST <SERVERS> <RAM> <DISK> <CPU> <NUM_CORES> <max_clients> <nome_do_FIFO_de_registo>
	DataCenter dc;

	if (argc != 8) { // needs to receive 7 arguments + cloudIST (argc != 8)
    	fprintf(stderr, "Usage: %s <servers> <ram> <disk> <cpus> <num_cores> <max_clients> <nome_do_FIFO_de_registo>\n", argv[0]);
    	return 1;
  	}

	datacenter_init(&dc); // inicializa o datacenter, definindo os valores iniciais para os campos da struct DataCenter

	size_t servers;
	size_t ram;
	size_t disk;
	double cpu;
	size_t num_cores;
	size_t max_clients;
	char nome_FIFO[MAX_PATH_SIZE];

	if (parse_size_t_arg(argv[1], &servers) != 0 || 
			parse_size_t_arg(argv[2], &ram) != 0 ||
			parse_size_t_arg(argv[3], &disk) != 0 ||
			parse_double_arg(argv[4], &cpu) != 0 ||
			parse_size_t_arg(argv[5], &num_cores) != 0 ||
			parse_string_arg(argv[7], nome_FIFO, MAX_PATH_SIZE) != 0 ||
			parse_size_t_arg(argv[6], &max_clients) != 0 ||
			max_clients == 0 || num_cores == 0) {
		fprintf(stderr, "Invalid command line arguments.\n"); 
		datacenter_destroy(&dc);
		return 1;
	}

	unlink(nome_FIFO); 
	if (mkfifo(nome_FIFO, 0777) < 0) exit(1); // cria um named pipe

	// -------------------------------------------------------------------------
	/* Atenção que com as alterações nos args o resto do código tem coisas erradas */
	// -------------------------------------------------------------------------

	/* printf("the input dir is: %s\n", input_dir); //test */
	// int num_files = 0;
	// struct dirent **files = read_input_files(input_dir, &num_files); // creates an array of pointers to struct dirent, each representing a valid configuration file in the input directory
	// if(num_files == 0 || files == NULL){
	//	fprintf(stderr, "Failed to read input files.\n");
	//	return 1;
	//}

	Resources resources = {
    .ram = ram,
    .disk = disk,
    .cpu = cpu
	};

	if(datacenter_configure(&dc, servers, &resources) != 0){
		fprintf(stderr, "Failed to configure Data Center.\n");
		return 1;
	}

	dc.local_cores = num_cores;

	/* int next = 0;
	pthread_mutex_t next_lock = PTHREAD_MUTEX_INITIALIZER;
	ThreadData args = { &dc, files, num_files, input_dir, &next, &next_lock };

	size_t nthreads = max_threads < (size_t)num_files ? max_threads : (size_t)num_files;
	pthread_t *threads = malloc(nthreads * sizeof(pthread_t));
	if (threads == NULL) {
		fprintf(stderr, "Failed to allocate threads.\n");
		return 1;
	}

	size_t created = 0;
	for (size_t t = 0; t < nthreads; t++) {
		if (pthread_create(&threads[t], NULL, thread, &args) != 0) {
			fprintf(stderr, "Failed to create thread.\n");
			break;
		}
		created++;
	}

	for (size_t t = 0; t < created; t++)
		pthread_join(threads[t], NULL);

	free(threads);

	free_input_files(files, num_files); // acrescentámos esta função para dar free dos ficheiros lidos do input_dir */
	int status;
	pid_t pid;
	while ((pid = wait(&status)) > 0)
		treatChild(&dc, pid);

	datacenter_destroy(&dc);
	return 0;
}