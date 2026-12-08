//FALTA ATUALIZAR MAKEFILE

#include <stdlib.h>
#include "buffer.h"

int buffer_init(PCBuffer *buffer, int capacity){
    if(buffer == NULL || capacity <= 0) {return -1;}

    buffer->items = malloc(sizeof(ConnectRequest) * (size_t)capacity);
    if(buffer->items == NULL) {return -1;}

    buffer->capacity = capacity;
    buffer->in = 0;
    buffer->out = 0;
    buffer->count = 0;

    pthread_mutex_init(&buffer->mutex, NULL);
    pthread_cond_init(&buffer->not_full, NULL);
    pthread_cond_init(&buffer->not_empty, NULL);

    return 0;
}

void buffer_destroy(PCBuffer *buffer){
    if(buffer == NULL){return;}

    free(buffer->items);
    buffer->items = NULL;

    pthread_mutex_destroy(&buffer->mutex);
    pthread_cond_destroy(&buffer->not_full);
    pthread_cond_destroy(&buffer->not_empty);
}

void buffer_send_request(PCBuffer *buffer, ConnectRequest request){
    pthread_mutex_lock(&buffer->mutex);

    //waits while the buffer is full
    while(buffer->count == buffer->capacity){
        pthread_cond_wait(&buffer->not_full, &buffer->mutex);
    }

    //insert request at "in"
    buffer->items[buffer->in] = request;
    buffer->in = (buffer->in + 1) % buffer->capacity;
    buffer->count++;

    //wake up one of the worker threads waiting for requests
    pthread_cond_signal(&buffer->not_empty);
    pthread_mutex_unlock(&buffer->mutex);
}

ConnectRequest buffer_get_request(PCBuffer *buffer){
    pthread_mutex_lock(&buffer->mutex);

    //waits while the buffer is empty
    while(buffer->count == 0){
        pthread_cond_wait(&buffer->not_empty, &buffer->mutex);
    }

    //get request from "out"
    ConnectRequest request = buffer->items[buffer->out];
    buffer->out = (buffer->out + 1) % buffer->capacity;
    buffer->count--;

    //wake up the host thread if it was waiting for space
    pthread_cond_signal(&buffer->not_full);
    pthread_mutex_unlock(&buffer->mutex);

    return request;
}