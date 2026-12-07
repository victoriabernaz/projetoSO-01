#ifndef IO_H
#define IO_H

#include <stddef.h>
#include "constants.h"

//opcodes
#define OP_CONNECT      1
#define OP_DISCONNECT   2
#define OP_DEFINE       3
#define OP_RESERVE      4
#define OP_RUN          5
#define OP_LIST         6


//shared struct between client and server for connect requests
typedef struct{
    char opcode;
    char request_pipe[MAX_FIFO_NAME_SIZE];
    char response_pipe[MAX_FIFO_NAME_SIZE];
    unsigned int client_id;
} ConnectMessage;

/** 
 * Reads exactly n bytes
 * @param fd File descriptor to read from
 * @param buf Buffer to read from
 * @param n Number of bytes

 * @return 0 on success
 * @return -1 otherwise
 */

 int read_all(int fd, void *buf, size_t n);


 /** 
 * Writes exactly n bytes
 * @param fd File descriptor to write on
 * @param buf Buffer to write to
 * @param n Number of bytes

 * @return 0 on success
 * @return -1 otherwise
 */

 int write_all(int fd, const void *buf, size_t n);


#endif //IO__H