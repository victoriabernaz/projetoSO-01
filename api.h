#ifndef API_H
#define API_H

#include "datacenter.h"

int cloudIst_connect(char const *req_pipe_path, char const *resp_pipe_path, char const *server_pipe_path, unsigned int client_id);

int cloudIst_disconnect(void);

int cloudIst_define(VMType vm_type);

int cloudIst_reserve(Reservation reservation);

int cloudIst_run(char *reservation_id);

int cloudIst_list_vms(void);

#endif //API__H