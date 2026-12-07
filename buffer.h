#ifndef BUFFER_H 
#define BUFFER_H

#include <pthread.h>
#include "constants.h"

typedef struct{
    char request_pipe[MAX_FIFO_NAME_SIZE];
    char response_pipe[MAX_FIFO_NAME_SIZE];
    unsigned int client_id;
    //pid do cliente??

} ConnectRequest;

typedef struct{
    ConnectRequest *items;
    int capacity;
    int in;
    int out;
    int count;
    pthread_mutex_t mutex;
    pthread_cond_t not_full; //wakes up producers, waits while the buffer is full
    pthread_cond_t not_empty; //wakes up workers, waits while the buffer is empty

} PCBuffer;

/** 
 * Initializes a producer-consumer buffer
 * @param buffer Pointer to the buffer
 * @param capacity Maximum number of elements that the buffer can hold
 *
 * @return 0 on success
 * @return -1 otherwise
*/
int buffer_init(PCBuffer *buffer, int capacity);

/** 
 * Destroys a buffer, freeing its resources
 * @param buffer Pointer to the buffer
*/
void buffer_destroy(PCBuffer *buffer);

/**
 * Sends a connection request into the buffer.
 * Blocks if the buffer is full.
 * @param buffer Pointer to the buffer.
 * @param request Connection request to be sent 
 */
void buffer_send_request(PCBuffer *buffer, ConnectRequest request);

/**
 * Gets a connection request from the buffer.
 * Blocks if the buffer is empty.
 * @param buffer Pointer to the buffer
 *
 * @return The obtained ConnectRequest  
 */
ConnectRequest buffer_get_request(PCBuffer *buffer);

#endif //BUFFER__H
