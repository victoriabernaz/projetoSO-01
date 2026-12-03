/* ???
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "api.h"
#include "constants.h"
#include "io.h"

static int fd_req = -1;
static int fd_resp = -1;
static char path_req[MAX_FIFO_NAME_SIZE];
static char path_resp[MAX_FIFO_NAME_SIZE];

int cloudIst_connect(char const *req_pipe_path, char const *resp_pipe_path,
                     char const *server_pipe_path, unsigned int client_id) {
    if (strlen(req_pipe_path) >= MAX_FIFO_NAME_SIZE ||
        strlen(resp_pipe_path) >= MAX_FIFO_NAME_SIZE) {
        fprintf(stderr, "FIFO name too long\n");
        return 1;
    }

    memset(path_req, 0, sizeof(path_req));
    memset(path_resp, 0, sizeof(path_resp));
    strcpy(path_req, req_pipe_path);
    strcpy(path_resp, resp_pipe_path);

    unlink(path_req);
    unlink(path_resp);
    if (mkfifo(path_req, 0666) < 0 || mkfifo(path_resp, 0666) < 0) {
        perror("mkfifo");
        return 1;
    }

    char msg[1 + 2 * MAX_FIFO_NAME_SIZE + sizeof(unsigned int) + sizeof(pid_t)];
    memset(msg, 0, sizeof(msg));
    size_t off = 0;

    msg[off++] = OP_CONNECT;
    memcpy(msg + off, path_req, MAX_FIFO_NAME_SIZE);  off += MAX_FIFO_NAME_SIZE;
    memcpy(msg + off, path_resp, MAX_FIFO_NAME_SIZE); off += MAX_FIFO_NAME_SIZE;
    memcpy(msg + off, &client_id, sizeof(client_id)); off += sizeof(client_id);
    pid_t pid = getpid();
    memcpy(msg + off, &pid, sizeof(pid));

    int fd_server = open(server_pipe_path, O_WRONLY);
    if (fd_server < 0) { perror("open server"); return 1; }
    if (write_all(fd_server, msg, sizeof(msg)) != 0) {
        close(fd_server);
        return 1;
    }
    close(fd_server);

    fd_req = open(path_req, O_WRONLY);
    if (fd_req < 0) { perror("open req"); return 1; }
    fd_resp = open(path_resp, O_RDONLY);
    if (fd_resp < 0) { perror("open resp"); return 1; }

    char result;
    size_t num_servers, ram, disk;
    double cpus;
    if (read_all(fd_resp, &result, sizeof(result)) != 0 ||
        read_all(fd_resp, &num_servers, sizeof(num_servers)) != 0 ||
        read_all(fd_resp, &ram, sizeof(ram)) != 0 ||
        read_all(fd_resp, &disk, sizeof(disk)) != 0 ||
        read_all(fd_resp, &cpus, sizeof(cpus)) != 0) {
        return 1;
    }
    if (result != 0) return 1;

    printf("Connected: %zu servers, %zu RAM, %zu disk, %.2f CPUs\n",
           num_servers, ram, disk, cpus);
    return 0;
}

int cloudIst_disconnect(void) {
    char op = OP_DISCONNECT;
    int ret = write_all(fd_req, &op, sizeof(op)) == 0 ? 0 : 1;

    close(fd_req);
    close(fd_resp);
    unlink(path_req);
    unlink(path_resp);
    return ret;
}
*/