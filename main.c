#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <pthread.h>
#include <sys/stat.h>
#include <signal.h>

#include "io.h"
#include "parser.h"
#include "datacenter.h"
#include "constants.h"
#include "datacenter_utils.h"
#include "clientsession.h"
#include "buffer.h"
#include "worker.h"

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

	Resources resources = {
    .ram = ram,
    .disk = disk,
    .cpu = cpu
	};

	if(datacenter_configure(&dc, servers, &resources) != 0){
		fprintf(stderr, "Failed to configure Data Center.\n");
		datacenter_destroy(&dc);
		return 1;
	}

	dc.local_cores = num_cores;

	unlink(nome_FIFO); 
	if (mkfifo(nome_FIFO, 0666) < 0) { // aqui estamos a criar um named pipe 
		// ver a diferença entre usar a flag 0777 e 0666
		perror("Failed to create FIFO");
		datacenter_destroy(&dc);
		return 1;
	}; // cria um named pipe

	int FIFO_registo_fd = open(nome_FIFO, O_RDWR); // abrimos o canal para a tarefa anfitriã, que vai receber os pedidos de registo dos clientes
	if (FIFO_registo_fd < 0) {
		perror("Failed to open registration FIFO");
		unlink(nome_FIFO);
		datacenter_destroy(&dc);
		return 1;
	}

	signal(SIGPIPE, SIG_IGN); // ignore SIGPIPE to prevent termination when writing to a closed pipe

	PCBuffer buffer;
	if (buffer_init(&buffer, (int)max_clients) != 0) {
		perror("Failed to initialize buffer.");
		unlink(nome_FIFO);
		datacenter_destroy(&dc);
		return 1;
	}

	WorkerArgs wargs = { &dc, &buffer, servers, ram, disk, cpu };
	pthread_t *threads = malloc(max_clients * sizeof(pthread_t));
	if (threads == NULL) {
		perror("malloc");
		return 1;
	}

	for (size_t i = 0; i < max_clients; i++) {
		if (pthread_create(&threads[i], NULL, worker, &wargs) != 0) {
			perror("pthread_create");
			return 1;
		}
	}

	while (1) {
		char buffer_registo[MAX_CONNECT_MSG_SIZE];
		char req_pipe_path[MAX_FIFO_NAME_SIZE];
		char resp_pipe_path[MAX_FIFO_NAME_SIZE];
		unsigned int client_id = 0;

		if (read_all(FIFO_registo_fd, buffer_registo, MAX_CONNECT_MSG_SIZE) != 0) {
			perror("Failed to read from registration FIFO");
			break;
		}

		char op_code = buffer_registo[0];
		if (op_code != 1){
			fprintf(stderr, "Invalid OP_CODE on registration FIFO: %d\n", op_code);
			continue;
		}
		
		memcpy(req_pipe_path, buffer_registo + 1, MAX_FIFO_NAME_SIZE);
		req_pipe_path[MAX_FIFO_NAME_SIZE - 1] = '\0';

		memcpy(resp_pipe_path, buffer_registo + 1 + MAX_FIFO_NAME_SIZE, MAX_FIFO_NAME_SIZE);
		resp_pipe_path[MAX_FIFO_NAME_SIZE - 1] = '\0';

		ConnectRequest req;
		memset(&req, 0, sizeof(req));
		memcpy(req.request_pipe, req_pipe_path, MAX_FIFO_NAME_SIZE);
		memcpy(req.response_pipe, resp_pipe_path, MAX_FIFO_NAME_SIZE);
		req.client_id = client_id;
		buffer_send_request(&buffer, req);
		memcpy(&client_id, buffer_registo + 1 + 2 * MAX_FIFO_NAME_SIZE, sizeof(unsigned int));

		/*
		int req_pipe_fd = open(req_pipe_path, O_RDONLY);
		if (req_pipe_fd < 0) {
			perror("Failed to open client request pipe");
			continue;
		}
		int resp_pipe_fd = open(resp_pipe_path, O_WRONLY);
		if (resp_pipe_fd < 0) {
			perror("Failed to open client response pipe");
			close(req_pipe_fd);
			continue;
		}
		
		char result = 0;
		if (parse_connect_resp(resp_pipe_fd, result, servers, ram, disk, cpu) != 0) {
			fprintf(stderr, "Failed to send connection response to client %u\n", client_id);
			close(req_pipe_fd);
			close(resp_pipe_fd);
			continue;
		}

		client_session(req_pipe_fd, resp_pipe_fd, client_id, &dc);

		close(req_pipe_fd);
		close(resp_pipe_fd); */
	}

	int status;
	pid_t pid;
	while ((pid = wait(&status)) > 0)
		treatChild(&dc, pid);

	datacenter_destroy(&dc);
	close(FIFO_registo_fd);
	unlink(nome_FIFO); // remove o named pipe
	return 0;
}