#include "clientsession.h"
#include "constants.h"
#include "datacenter.h"
#include "io.h"
#include "datacenter_utils.h"
#include "timeout.h"

#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/types.h>
#include <string.h>
#include <stdlib.h>

int client_session(int req_fd, int resp_fd, unsigned int client_id, pid_t client_pid, DataCenter *dc) {
    unsigned int reservation_timeout = 0;
    int running = 1;
    int has_reservation = 0;
    char reservation_id[MAX_STRING_SIZE];
    memset(reservation_id, 0, sizeof(reservation_id));

    while(running){

        char opcode;
        if (read_all(req_fd, &opcode, sizeof(char)) != 0) break; // means client closed the pipe (EOF)

        collect_children(dc);

        switch(opcode){
            case OP_DISCONNECT: {
                running = 0;
                break;
            }

            case OP_DEFINE: {
                // D <TIPO_VM> <DIR_INPUTS> <CAMINHO_EXEC> <RAM> <DISCO> <VCPU>
                VMType vm;
                memset(&vm, 0, sizeof(VMType));

                char result = 1;
                if (read_all(req_fd, vm.id, MAX_STRING_SIZE) != 0 ||
                    read_all(req_fd, vm.input_folder, MAX_PATH_SIZE) != 0 ||
                    read_all(req_fd, vm.exec_path, MAX_PATH_SIZE) != 0 ||
                    read_all(req_fd, &vm.required.ram, sizeof(size_t)) != 0 ||
                    read_all(req_fd, &vm.required.disk, sizeof(size_t)) != 0 ||
                    read_all(req_fd, &vm.required.cpu, sizeof(double)) != 0){
                        running = 0;
                        break;
                    }

                vm.id[MAX_STRING_SIZE - 1] = '\0';
                vm.input_folder[MAX_PATH_SIZE - 1] = '\0';
                vm.exec_path[MAX_PATH_SIZE - 1] = '\0';

                pthread_mutex_lock(&dc->lock);
                result = (char)datacenter_define_VM(dc, &vm);
                pthread_mutex_unlock(&dc->lock);
                
                if (write_all(resp_fd, &result, sizeof(result)) != 0) {
                    running = 0;
                    break;
                }
                break;
            }

            case OP_RESERVE: {
                /*
                (char) OP_CODE=4 | (char*)  reservation_id | (size_t)  items_count |
                { (char*) vm_type_id, (size_t) amount, (size_t) server_id } [items_count]  
                */
                Reservation res;
                memset(&res, 0, sizeof(Reservation));
                res.client_id = client_id;

                char result = 1;
                if (read_all(req_fd, res.id, MAX_STRING_SIZE) != 0 ||
                    read_all(req_fd, &res.items_count, sizeof(size_t)) != 0){
                        running = 0;
                        break;
                }
                res.id[MAX_STRING_SIZE - 1] = '\0';

                size_t num = res.items_count;
                int possible = (num <= MAX_RESERVATIONS_ITEMS) ? 1 : 0;

                for (size_t i = 0; i < num; i++) {
                    ReservationItem item;
                    memset(&item, 0, sizeof(ReservationItem));
                    if (read_all(req_fd, item.vm_type_id, MAX_STRING_SIZE) != 0 ||
                        read_all(req_fd, &item.amount, sizeof(size_t)) != 0 ||
                        read_all(req_fd, &item.server_id, sizeof(size_t)) != 0) {
                            running = 0;
                            break;
                    }

                    item.vm_type_id[MAX_STRING_SIZE - 1] = '\0';

                    if (possible) res.items[i] = item;
                }
                if (running && read_all(req_fd, &res.timeout, sizeof(unsigned int)) != 0)
                    running = 0;

                if (!running) break;

                if (possible && !has_reservation) {
                    pthread_mutex_lock(&dc->lock);
                    result = (char)datacenter_reserve(dc, &res);
                    pthread_mutex_unlock(&dc->lock);
                    if (result == 0) {
                        reservation_timeout = res.timeout;
                        has_reservation = 1;
                        memcpy(reservation_id, res.id, MAX_STRING_SIZE);
                    }
                }

                if (write_all(resp_fd, &result, sizeof(result)) != 0) {
                    running = 0;
                    break;
                }
                break;
            }

            case OP_RUN: {
                /*
                (char) OP_CODE=5 | (char[40]) reservation_id 
                */
                char run_id[MAX_STRING_SIZE];
                memset(run_id, 0, sizeof(run_id));

                if (read_all(req_fd, run_id, MAX_STRING_SIZE) != 0) {
                    running = 0;
                    break;
                }
                run_id[MAX_STRING_SIZE - 1] = '\0';

                pthread_mutex_lock(&dc->lock);
                char result = (char)datacenter_execute(dc, run_id);
                pthread_mutex_unlock(&dc->lock);
                if (write_all(resp_fd, &result, sizeof(result)) != 0) {
                    running = 0;
                    break;
                }
                if (result == 0 && has_reservation  && reservation_timeout > 0) {
                    TimeoutArgs *a = malloc(sizeof(TimeoutArgs));

                    if (a != NULL) {
                        a->dc = dc;
                        memcpy(a->res_id, run_id, MAX_STRING_SIZE);
                        a->client_id = client_id;
                        a->timeout = reservation_timeout;
                        a->client_pid = client_pid;
                        pthread_t tid;
                        if(pthread_create(&tid, NULL, timeout_thread, a) == 0)
                            pthread_detach(tid);
                        else
                            free(a);
                    }
                }
                break;
            }
            case OP_LIST: {
                /*
                (char) OP_CODE=6
                TEM QUE LISTAR TODAS AS VMs QUER ESTEJAM EM EXECUÇÃO OU NÃO
                */
                size_t len;
                char *message = all_datacenters_vms_msg(dc, &len);
                if (!message) {
                    char erro = 1;
                    if (write_all(resp_fd, &erro, sizeof(erro)) != 0) {
                        running = 0;
                        break;
                    }
                    break;
                }
                int vitoria = write_all(resp_fd, message, len);
                free(message);
                if (vitoria != 0) {
                    running = 0;
                    break;
                }
                break;
            }

            default:
                break;
        }
    }
    if (has_reservation) {
        release_reservation(dc, reservation_id, client_id);
    }
    return 0;
}