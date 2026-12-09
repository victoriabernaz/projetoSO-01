#include "clientsession.h"
#include "constants.h"
#include "datacenter.h"

int client_session(int req_fd, int resp_fd, unsigned int client_id, DataCenter *dc) {
    while(1){
        int has_reservation = 0;
        char opcode;
        if (read_all(req_fd, &opcode, sizeof(char)) != 0) break; // means client closed the pipe (EOF)

        switch(opcode){
            case OP_DISCONNECT: goto end;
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
                        goto end;
                    }

                vm.id[MAX_STRING_SIZE - 1] = '\0';
                vm.input_folder[MAX_PATH_SIZE - 1] = '\0';
                vm.exec_path[MAX_PATH_SIZE - 1] = '\0';

                result = (char)datacenter_define_VM(&dc, &vm);
                
                if (write_all(resp_fd, &result, sizeof(result)) != 0) goto end;
                break;
            }
            case OP_RESERVE: {
                Reservation res;
                memset(&res, 0, sizeof(Reservation));

                char result = 1;
                if (read_all(req_fd, res.id, MAX_STRING_SIZE) != 0 ||
                    read_all(req_fd, &res.items_count, sizeof(size_t)) != 0){
                        goto end;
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
                            goto end;
                    }
                    item.vm_type_id[MAX_STRING_SIZE - 1] = '\0';

                    if (possible) res.items[i] = item;
                }

                if (possible && !has_reservation) {
                    result = (char)datacenter_reserve(&dc, &res);
                    if (result == 0) has_reservation = 1;
                }

                if (write_all(resp_fd, &result, sizeof(result)) != 0) goto end;
                break;
            }

            case OP_RUN:
            case OP_LIST:
        }
    }

    end:
    return 0;
}