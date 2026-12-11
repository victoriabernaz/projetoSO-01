#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "datacenter.h"
#include "api.h"
#include "constants.h"
#include "io.h"

static int fd_request = -1;
static int fd_response = -1;
static char path_request[MAX_FIFO_NAME_SIZE];
static char path_response[MAX_FIFO_NAME_SIZE];

//converts the VM's state to a string
static const char *vm_state_to_str(char state){
    if(state == VM_STATE_RESERVED) 
        return "RESERVED";
    else if(state == VM_STATE_RUNNING)
        return "RUNNING";
    else if (state == VM_STATE_TERMINATED)
        return "TERMINATED";
    else
        return "UNKNOWN";
}

//closes descriptors and deletes a client's FIFOs
static void cleanup(void){

    if(fd_request >= 0){
        close(fd_request);
        fd_request = -1;
    }
    if(fd_response >= 0){
        close(fd_response);
        fd_response = -1;
    }
    unlink(path_request);
    unlink(path_response);
}


int cloudIst_connect(char const *req_pipe_path, char const *resp_pipe_path, char const *server_pipe_path, unsigned int client_id) {

    if(req_pipe_path == NULL || resp_pipe_path == NULL || server_pipe_path == NULL)
        return 1;

    if (strlen(req_pipe_path) >= MAX_FIFO_NAME_SIZE || strlen(resp_pipe_path) >= MAX_FIFO_NAME_SIZE) {
        fprintf(stderr, "FIFO name too long\n");
        return 1;
    }

    //stores the names locally  
    memset(path_request, 0, sizeof(path_request));
    memset(path_response, 0, sizeof(path_response));
    strcpy(path_request, req_pipe_path);
    strcpy(path_response, resp_pipe_path);

    unlink(path_request);
    unlink(path_response);
    if (mkfifo(path_request, 0666) < 0 || mkfifo(path_response, 0666) < 0) { // 0666 ou 0777?
        perror("mkfifo");
        cleanup();
        return 1;
    }

    //open FIFO and send connection request
    int fd_server = open(server_pipe_path, O_WRONLY);
    if (fd_server < 0) { 
        perror("open server"); 
        cleanup();
        return 1; 
    }

    //the whole connect message must go in a single write() (<= PIPE_BUF) so that
    //concurrent clients cannot interleave their messages on the registration FIFO
    char msg[MAX_CONNECT_MSG_SIZE];
    size_t off = 0;
    pid_t pid = getpid();
    memset(msg, 0, sizeof(msg));
    msg[off++] = OP_CONNECT;
    memcpy(msg + off, path_request, MAX_FIFO_NAME_SIZE);  off += MAX_FIFO_NAME_SIZE;
    memcpy(msg + off, path_response, MAX_FIFO_NAME_SIZE); off += MAX_FIFO_NAME_SIZE;
    memcpy(msg + off, &client_id, sizeof(client_id));     off += sizeof(client_id);
    memcpy(msg + off, &pid, sizeof(pid));
    if (write_all(fd_server, msg, sizeof(msg)) != 0) {
        close(fd_server);
        cleanup();
        return 1;
    }
    close(fd_server);

    //open this session's FIFOs
    fd_request = open(path_request, O_WRONLY);
    if (fd_request < 0) { 
        perror("open req");
        cleanup();
        return 1; 
    }
    fd_response = open(path_response, O_RDONLY);
    if (fd_response < 0) { 
        perror("open resp"); 
        cleanup();
        return 1; 
    }

    //read the server's answer
    char result;
    size_t num_servers, ram, disk;
    double cpus;
    if (read_all(fd_response, &result, sizeof(result)) != 0 ||
        read_all(fd_response, &num_servers, sizeof(num_servers)) != 0 ||
        read_all(fd_response, &ram, sizeof(ram)) != 0 ||
        read_all(fd_response, &disk, sizeof(disk)) != 0 ||
        read_all(fd_response, &cpus, sizeof(cpus)) != 0) {
        cleanup();
        return 1;
    }
    if (result != 0){
        cleanup();
        return 1;
    }

    printf("Connected: %zu servers, %zu RAM, %zu disk, %.2f CPUs\n", num_servers, ram, disk, cpus);
    return 0;
}

int cloudIst_disconnect(void) {
    if(fd_response < 0)
        return 1;

    char opcode = OP_DISCONNECT;
    int ret = write_all(fd_request, &opcode, sizeof(opcode));

    cleanup();
    if(ret == 0) {return 0;}
    else {return 1;}
}

int cloudIst_define(VMType vm_type){
    char opcode = OP_DEFINE;
    char id[MAX_STRING_SIZE];
    char input_folder[MAX_PATH_SIZE] = {0};
    char exec_path[MAX_PATH_SIZE] = {0};

    strncpy(id, vm_type.id, MAX_STRING_SIZE - 1);
    strncpy(input_folder, vm_type.input_folder, MAX_PATH_SIZE - 1);
    strncpy(exec_path, vm_type.exec_path, MAX_PATH_SIZE - 1);

    if (write_all(fd_request, &opcode, sizeof(opcode)) != 0 ||
        write_all(fd_request, id, sizeof(id)) != 0 ||
        write_all(fd_request, input_folder, sizeof(input_folder)) != 0 ||
        write_all(fd_request, exec_path, sizeof(exec_path)) != 0 ||
        write_all(fd_request, &vm_type.required.ram, sizeof(size_t)) != 0 ||
        write_all(fd_request, &vm_type.required.disk, sizeof(size_t)) != 0 ||
        write_all(fd_request, &vm_type.required.cpu, sizeof(double)) != 0) {
        return 1;
    }

    char result;
    if(read_all(fd_response, &result, sizeof(result)) != 0)
        return 1;
    if(result == 0){return 0;}
    else{return 1;}
}

int cloudIst_reserve(Reservation reservation){
    char opcode = OP_RESERVE;
    char res_id[MAX_STRING_SIZE] = {0};
    strncpy(res_id, reservation.id, MAX_STRING_SIZE - 1);

    if((write_all(fd_request, &opcode, sizeof(opcode)) != 0 ||
        write_all(fd_request, res_id, sizeof(res_id)) != 0 ||
        write_all(fd_request, &reservation.items_count, sizeof(size_t)) != 0)){
            return 1;
    }
    for (size_t i = 0; i < reservation.items_count; i++) {
        char vm_type_id[MAX_STRING_SIZE] = {0};
        strncpy(vm_type_id, reservation.items[i].vm_type_id, MAX_STRING_SIZE - 1);

        if (write_all(fd_request, vm_type_id, sizeof(vm_type_id)) != 0 ||
            write_all(fd_request, &reservation.items[i].amount, sizeof(size_t)) != 0 ||
            write_all(fd_request, &reservation.items[i].server_id, sizeof(size_t)) != 0) {
            return 1;
        }
    }
    if (write_all(fd_request, &reservation.timeout, sizeof(unsigned int)) != 0) {
        return 1;
    }
    char result;
    if(read_all(fd_response, &result, sizeof(result)) != 0)
        return 1;
    if(result == 0){return 0;}
    else{return 1;}

}

int cloudIst_run(char *reservation_id){
    char opcode = OP_RUN;
    char res_id[MAX_STRING_SIZE] = {0};
    strncpy(res_id, reservation_id, MAX_STRING_SIZE - 1);

    if(write_all(fd_request, &opcode, sizeof(opcode)) != 0 || write_all(fd_request, res_id, sizeof(res_id)) != 0){
        return 1;
    }

    char result;
    if(read_all(fd_response, &result, sizeof(result)) != 0)
        return 1;
    if(result == 0){return 0;}
    else{return 1;}
}

int cloudIst_list_vms(void){
    char opcode  = OP_LIST;
    if(write_all(fd_request, &opcode, sizeof(opcode)) != 0){
        return 1;
    }
    char result;
    size_t num_vms;
    if  (read_all(fd_response, &result, sizeof(result)) != 0 ||
        read_all(fd_response, &num_vms, sizeof(num_vms)) != 0){
        return 1;
    }

    if(result != 0){return 1;}

    for(size_t i = 0; i < num_vms; i++){
        char vm_id[MAX_VM_ID_STRING];
        char vm_type_id[MAX_STRING_SIZE];
        int client_id;
        size_t server_id;
        char vm_state;

        if(read_all(fd_response, vm_id, sizeof(vm_id)) != 0 ||
            read_all(fd_response, vm_type_id, sizeof(vm_type_id)) != 0 ||
            read_all(fd_response, &client_id, sizeof(client_id)) != 0 ||
            read_all(fd_response, &server_id, sizeof(server_id)) != 0 ||
            read_all(fd_response, &vm_state, sizeof(vm_state)) != 0) {
            return 1;
        }
        printf("VM %s (type: %s, client: %d, server: %zu, state: %s)\n", vm_id, vm_type_id, client_id, server_id, vm_state_to_str(vm_state));
    }
    return 0;
}


