#ifndef CLIENTSESSION_H
#define CLIENTSESSION_H 

#include "datacenter.h"

int client_session(int req_fd, int resp_fd, unsigned int client_id, DataCenter *dc);

#endif // CLIENTSESSION_H