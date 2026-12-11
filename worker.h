#ifndef WORKER_H
#define WORKER_H

#include "datacenter.h"
#include "buffer.h"

#include <stddef.h>

typedef struct {
	DataCenter *dc;
	PCBuffer *buffer;
	size_t servers, ram, disk;
	double cpu;
} WorkerArgs;

/**
 * Processes the worker threads.
 * 
 * @param arg Void pointer to the argument treated by the function.
 */
void *worker(void *arg);

#endif // WORKER_H