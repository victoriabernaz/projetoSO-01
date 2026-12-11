#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <pthread.h>
#include <sys/stat.h>
#include <time.h>
#include <signal.h>

#include "api.h"
#include "parser.h"
#include "datacenter.h"
#include "constants.h" 
#include "inputfiles.h"
#include "datacenter_utils.h"

//flag modificada dentro do signal handler
static volatile sig_atomic_t timed_out = 0;

static void handle_sigusr1(int sig){
    (void) sig;
    timed_out = 1;
}

int main(int argc, char **argv){
    /*client <id_do_cliente> <nome_FIFO_request> <nome_FIFO_response> <nome_do_FIFO_de_registo> [ficheiro_input]*/
	if (argc != 5 && argc != 6) { // 5 args for stdin, 6 for a file
    	fprintf(stderr, "Usage: %s <id_do_cliente> <nome_FIFO_request> <nome_FIFO_response> <nome_do_FIFO_de_registo> [ficheiro_input]\n", argv[0]);
    	return 1;
  	}

    //register SIDUSR1 handler without SA_RESTART to unlock read or sleep
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigusr1;
    sigemptyset(&sa.sa_mask);
    if(sigaction(SIGUSR1, &sa, NULL) < 0){
        perror("sigaction");
        return 1;
    }

    int id;
    char request_pipe[MAX_FIFO_NAME_SIZE];
    char response_pipe[MAX_FIFO_NAME_SIZE];
    char register_pipe[MAX_PATH_SIZE];

    if (parse_int_arg(argv[1], &id) != 0 || id < 0 ||
			parse_string_arg(argv[2], request_pipe, sizeof(request_pipe)) != 0 ||
			parse_string_arg(argv[3], response_pipe, sizeof(response_pipe)) != 0 ||
            parse_string_arg(argv[4], register_pipe, sizeof(register_pipe)) != 0) {
		fprintf(stderr, "Invalid command line arguments.\n"); 
		return 1;
	}

    //open input file if present, otherwise, read from stdin
    int input_fd = STDIN_FILENO;
    if(argc == 6){
        input_fd = open(argv[5], O_RDONLY);
        if(input_fd < 0){
            perror("Failed to open input file");
            return 1;
        }
    }

    //connect to server
    if(cloudIst_connect(request_pipe, response_pipe, register_pipe, (unsigned int) id) != 0){
        fprintf(stderr, "Failed to connect to CloudIST server.\n");
        if(argc == 6)
            close(input_fd);
        return 1;
    }

    //read commands up until EOC
    int running = 1;
    while(running && !timed_out){
        Command cmd = get_next_command(input_fd);

        switch(cmd){
            case CMD_DEFINE:{
                VMType vm = {0};
                if(parse_define(input_fd, &vm) == 0){
                    if(cloudIst_define(vm) != 0){
                        fprintf(stderr, "Failed to define VM type %s\n", vm.id);
                    }
                }
                else{
                    fprintf(stderr, "Invalid define command.\n");
                }
                break;
            }
            case CMD_RESERVE:{
                Reservation res = {0};
                res.items_count = parse_reserve(input_fd, &res, MAX_RESERVATIONS_ITEMS);
                if(res.items_count > 0){
                    if(cloudIst_reserve(res) != 0){
                        fprintf(stderr, "Failed to reserve %s\n", res.id);
                    }
                }
                else
                    fprintf(stderr, "Invalid reserve command.\n");
                break;
            }
            case CMD_EXECUTE:{
                char res_id[MAX_STRING_SIZE] = {0};
                if(parse_execute(input_fd, res_id) == 0){
                    if(cloudIst_run(res_id) != 0){
                        fprintf(stderr, "Failed to execute reservation %s\n", res_id);
                    }
                }
                else
                    fprintf(stderr, "Invalid execute command.\n");
                break;
            }
            case CMD_LIST:{
                if(cloudIst_list_vms() != 0){
                    fprintf(stderr, "Failed to list VMs.\n");
                }
                break;
            }
            case CMD_WAIT: {
                //E runs locally
                unsigned int delay_ms = 0;
                if(parse_wait(input_fd, &delay_ms) == 0){
                    // NÃO SEI SE ESTA PARTE ESTÁ BEM!!! MAS COMPILA
                    struct timespec delay = { delay_ms / 1000, (delay_ms % 1000) * 1000000L};
                    nanosleep(&delay, NULL);
                }
                else
                    fprintf(stderr, "Invalid wait command.\n");
                break;
            }
            case CMD_EMPTY:
            case CMD_HELP:
                break;
            case CMD_INVALID:{
                fprintf(stderr, "Invalid command.\n");
                break;
            }
            case CMD_QUIT:
            case EOC:{
                running = 0;
                break; 
            }
        }
    }
    //server sent SIGUSR1 by timeout
    if(timed_out)
        fprintf(stderr, "Error: reservation exceeded maximum execution time(SIGUSR1 received).\n");

    //disconnect and close file
    cloudIst_disconnect();
    if(argc == 6)
        close(input_fd);

    return 0;
}
    