#include "timeout.h"

#include <string.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <pthread.h>

int signal_reservation_vms(DataCenter *dc, const char *res_id, unsigned int client_id, int sig) {
    int sent = 0;
    pthread_mutex_lock(&dc->lock);
    for (size_t i = 0; i < dc->num_reservations; i++) {
        Reservation *r = &dc->reservations[i];
        if (strcmp(r->id, res_id) != 0 || r->client_id != client_id ||
            r->state != RES_STATE_RUNNING)
            continue;
        for (size_t j = 0; j < r->num_vms; j++) {
            VM *vm = r->vms[j];
            if (vm->state == VM_STATE_RUNNING && vm->pid > 0) {
                kill(vm->pid, sig);
                sent++;
            }
        }
        break;
    }
    pthread_mutex_unlock(&dc->lock);
    return sent;
}

void *timeout_thread(void *arg) {
    TimeoutArgs *a = arg;

    sleep(a->timeout);
    collect_children(a->dc);                 

    if (signal_reservation_vms(a->dc, a->res_id, a->client_id, SIGTERM) > 0) {
        sleep(2);
        collect_children(a->dc);
        signal_reservation_vms(a->dc, a->res_id, a->client_id, SIGKILL);
        if (a->client_pid > 0)
            kill(a->client_pid, SIGUSR1);
    }
    free(a);
    return NULL;
}