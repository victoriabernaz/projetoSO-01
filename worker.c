#include "worker.h"
#include "clientsession.h"
#include "parser.h"
#include "buffer.h"

#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>

void *worker(void *arg) {
	WorkerArgs *wargs = arg;

	while(1) {
		ConnectRequest req = buffer_get_request(wargs->buffer); // Blocks until a request is available.

		int req_fd = open(req.request_pipe, O_RDONLY);
		if (req_fd < 0) {
			perror("open request pipe");
			continue;
		}

		int resp_fd = open(req.response_pipe, O_WRONLY);
		if (resp_fd < 0) {
			perror("open response pipe");
			close(req_fd);
			continue;
		}

		if (parse_connect_resp(resp_fd, 0, wargs->servers, wargs->ram, wargs->disk, wargs->cpu) == 0) {
			client_session(req_fd, resp_fd, req.client_id, req.pid, wargs->dc);
		}

		close(req_fd);
		close(resp_fd);
	}

	return NULL;
}