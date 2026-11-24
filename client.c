#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <pthread.h>

#include "parser.h"
#include "datacenter.h"
#include "constants.h"
#include "inputfiles.h"
#include "datacenter_utils.h"

int main(int argc, char **argv){
    /*client <id_do_cliente> <nome_FIFO_request> <nome_FIFO_response> <nome_do_FIFO_de_registo> [ficheiro_input]*/
	if (argc != 5) { // needs to receive 7 arguments + cloudIST (argc != 8)
    	fprintf(stderr, "Usage: %s <id_do_cliente> <nome_FIFO_request> <nome_FIFO_response> <nome_do_FIFO_de_registo> [ficheiro_input]\n", argv[0]);
    	return 1;
  	}

    int id;
    char request;
    char response;
    char registo;

    if (parse_int_arg(argv[1], &id) != 0 || 
			parse_string_arg(argv[2], &request, MAX_PATH_SIZE) != 0 ||
			parse_string_arg(argv[3], &response, MAX_PATH_SIZE) != 0 ||
			parse_string_arg(argv[4], &registo, MAX_PATH_SIZE) != 0) {
		fprintf(stderr, "Invalid command line arguments.\n"); 
		return 1;
	}

    if(argc == 6){
        char input_file;

        if (parse_string_arg(argv[5], &input_file, MAX_PATH_SIZE)) {
            fprint(stderr, "Invalid command line arguments.\n");
            return 1;
        }
    }

    int frequest, fresponse, n;
    char buf[MAX_BUFFER_SIZE];

    unlink(request);
    unlink(response);
    unlink(registo);

    if (mkfifo(request, 0777) < 0) exit(1);
    if (mkfifo(response, 0777) < 0) exit(1);
    if (mkfifo(registo, 0777) < 0) exit(1);

    if((frequest = open(request, O_RDONLY)) < 0) exit(1);
    if((fresponse = open(response, O_WRONLY)) < 0) exit(1);

    for (;;) {
        n = read(frequest, buf, MAX_BUFFER_SIZE);
        if (n <= 0) break;
        trataPedido(buf); // FALTA FUNÇÃO QUE TRATA O PEDIDO
        n = write(fresponse, buf, MAX_BUFFER_SIZE);
    }
    close(frequest);
    close(fresponse);
    
    unlink(request);
    unlink(response);

    return 0;
}