#ifndef TIMEOUT_H
#define TIMEOUT_H

#include "datacenter_utils.h"

typedef struct {
    DataCenter *dc;
    char res_id[MAX_STRING_SIZE];
    unsigned int client_id;
    unsigned int timeout;
    pid_t client_pid;
} TimeoutArgs;

int signal_reservation_vms(DataCenter *dc, const char *res_id, unsigned int client_id, int sig);

void *timeout_thread(void *arg);

#endif // TIMEOUT_H