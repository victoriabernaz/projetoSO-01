#include "datacenter_utils.h"
#include "parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <pthread.h>

VMType *VMType_exists(DataCenter *dc, const char* type_id){
	for(size_t i = 0; i < dc->num_vm_types; i++){
		if(strncmp(type_id, dc->vm_types[i].id, MAX_STRING_SIZE) == 0){
			return &dc->vm_types[i];
		}
	}
	return NULL;
}

/**
 * Checks if a reservation with the given id already exists in the Data Center.
 * 
 * @param dc Pointer to Data Center.
 * @param reservation_id Id of the reservation being checked.
 * 
 * @return 1 if the reservation exists.
 * @return 0 if the reservation does not exist.
 */	
static int reservation_exists(DataCenter *dc, const char* reservation_id){
	for(size_t i = 0; i < dc->num_reservations; i++){
		if(strncmp(reservation_id, dc->reservations[i].id, MAX_STRING_SIZE) == 0){
			return 1;
		}
	}
	return 0;
}

int reservation_validate(DataCenter *dc, Reservation *reservation) {
	if(reservation_exists(dc, reservation->id)){
		fprintf(stderr, "Reservation with id %s already exists.\n", reservation->id);
		return 1;
	}

	Resources available[dc->num_servers];
	size_t hosted_count[dc->num_servers];
	size_t vms_count = 0;

	/* Copy current server resources and hosted_vms so we can simulate the allocation. */
	for (size_t i = 0; i < dc->num_servers; i++) {
		available[i] = dc->servers[i].available;
		hosted_count[i] = dc->servers[i].num_hosted_vms;
	}

	for (size_t i = 0; i < reservation->items_count; i++) {
		ReservationItem *item = &reservation->items[i];

		if (item->amount == 0) {
			fprintf(stderr, "Reservation item must request at least one VM.\n");
			return 1;
		}

		VMType *vm_type = VMType_exists(dc, item->vm_type_id);

		if(vm_type == NULL){
			fprintf(stderr, "VM of type %s does not exist\n", item->vm_type_id);
			return 1;
		}

		if (item->server_id == 0 || item->server_id > dc->num_servers) {
			fprintf(stderr, "Invalid server in reservation.\n");
			return 1;
		}

		for (size_t j = 0; j < item->amount; j++) {
			if(vms_count >= MAX_RESERVATION_VMS){
				fprintf(stderr, "Reached max of VMS for a reservation.\n");
				return 1;
			}
			
			if (hosted_count[item->server_id - 1] >= MAX_HOSTED_VMS) {
        fprintf(stderr,
                "Server \"%zu\" reached the maximum number of hosted VMs.\n",
                item->server_id);
        return 1;
    	}

			if (!resources_can_fit(available[item->server_id-1], vm_type->required)) {
				fprintf(stderr, "Server \"%zu\" does not have enough resources.\n", item->server_id);
				return 1;
			}

			resources_sub(&available[item->server_id-1], vm_type->required);
			hosted_count[item->server_id-1]++;
			vms_count++; // One VM "reserved"
		}

		// Attach vm_type to item for later use.
		item->vm_type = vm_type;
	}

	return 0;
}

/**
 * Rolls back the changes made by a reservation operation.
 * 
 * @param reservation Pointer to the reservation being rolled back.
 * @param initial_vms Number of VMs that existed before the operation.
 */
static void reservation_rollback(Reservation *reservation, size_t initial_vms){
	while (reservation->num_vms > initial_vms) {
		VM *vm = reservation->vms[reservation->num_vms - 1];

		Server *server = vm->server;

		// Restore resources
		resources_add(&server->available, vm->type->required);

		// Remove VM from server hosted list
		server->num_hosted_vms--;

		server->hosted_vms[server->num_hosted_vms] = NULL;

		// Remove VM from reservation
		reservation->num_vms--;

		reservation->vms[reservation->num_vms] = NULL;

		free(vm);
	}
}

int reservation_commit(DataCenter *dc, Reservation *reservation){
	// Keep track of how many vms existed before.
	size_t initial_vms = reservation->num_vms;

	for (size_t i = 0; i < reservation->items_count; i++) {
		ReservationItem *item = &reservation->items[i];
		Server *server = &dc->servers[item->server_id - 1];

		for (size_t j = 0; j < item->amount; j++) {
			VM *new_vm = calloc(1, sizeof(VM));
			if (new_vm == NULL) {
				fprintf(stderr, "Failed to allocate VM.\n");
				reservation_rollback(reservation, initial_vms);
				return 1;
			}

			snprintf(new_vm->id,
				MAX_VM_ID_STRING,
				"%s_%zu",
				reservation->id,
				reservation->num_vms + 1
			);

			new_vm->type = item->vm_type;
			new_vm->server = server;
			new_vm->state = VM_STATE_RESERVED;
			new_vm->client_id = reservation->client_id;

			resources_sub(&server->available, item->vm_type->required);

			server->hosted_vms[server->num_hosted_vms++] = new_vm;
			reservation->vms[reservation->num_vms++] = new_vm;
		}
	}

	reservation->state = RES_STATE_PENDING;

	return 0;
}

Reservation *find_pending_reservation(DataCenter *dc, const char *reservation_id) {
	Reservation *res = NULL;

	for (size_t i = 0; i < dc->num_reservations; i++) {
		if (strcmp(dc->reservations[i].id, reservation_id) == 0) {
			res = &dc->reservations[i];
			break;
		}
	}

	if (!res) {
		fprintf(stderr, "Reservation ID %s not found.\n", reservation_id);
		return NULL;
	}

	if (res->state != RES_STATE_PENDING) {
		fprintf(stderr, "Reservation ID %s is not in a pending state.\n", reservation_id);
		return NULL;
	}

	return res;
}

void reservation_destroy(DataCenter *dc, Reservation *reservation) {
	// Free every VM belonging to the reservation.
	for (size_t i = 0; i < reservation->num_vms; i++) {
		VM *vm = reservation->vms[i];
		Server *server = vm->server;

		// Return the VM resources back to the hosting server.
		resources_add(&server->available, vm->type->required);

		// Remove the VM from the server's hosted VM list.
		for (size_t j = 0; j < server->num_hosted_vms; j++) {
			if (server->hosted_vms[j] == vm) {
				// Shift the remaining VMs one position to the left.
				memmove(&server->hosted_vms[j],
								&server->hosted_vms[j + 1],
								(server->num_hosted_vms - j - 1) * sizeof(VM *));

				server->num_hosted_vms--;
				break;
			}
		}

		free(vm);
		reservation->vms[i] = NULL;
	}

	reservation->num_vms = 0;

	// Find the reservation inside the Data Center reservation list.
	size_t idx;
	for (idx = 0; idx < dc->num_reservations; idx++) {
			if (&dc->reservations[idx] == reservation)
				break;
	}

	// Reservation not found (should never happen).
	if (idx == dc->num_reservations)
		return;

	// Remove the reservation by shifting the remaining ones.
	memmove(&dc->reservations[idx],
					&dc->reservations[idx + 1],
					(dc->num_reservations - idx - 1) * sizeof(Reservation));

	dc->num_reservations--;
}

void spawn_vm_child(VM *vm, const char *vm_dir, double cpu_percent) {
	struct rlimit lim;

	char exec_abs[MAX_PATH_SIZE];
	if (absolute_path(vm->type->exec_path, exec_abs, sizeof(exec_abs)) != 0) {
		perror("absolute_path");
		_exit(1);
	}

	lim.rlim_cur = lim.rlim_max = (rlim_t)vm->type->required.ram << 30;
	setrlimit(RLIMIT_AS, &lim);

	lim.rlim_cur = lim.rlim_max = (rlim_t)vm->type->required.disk << 30;
	setrlimit(RLIMIT_FSIZE, &lim);

	if (chdir(vm_dir) != 0) {
		perror("chdir");
		_exit(1);
	}

	char cpu_str[32];
	snprintf(cpu_str, sizeof(cpu_str), "%.0f", cpu_percent);

	execlp("cpulimit", "cpulimit", "-q", "-f", "-l", cpu_str, "--", exec_abs, (char *)NULL);

	execl(exec_abs, exec_abs, (char *)NULL);

	perror("execl");
	_exit(1);
}

int copy_file(const char *source, const char *destiny){
	int sourceFd, destinyFd;
	mode_t filePerms;
	ssize_t numRead;
	char buffer[MAX_BUFFER_SIZE];
	
	sourceFd = open(source, O_RDONLY);
	if (sourceFd == -1){
		perror("Error opening source file");
		return -1;
	}

	filePerms = S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH;
	destinyFd = open(destiny, O_WRONLY | O_CREAT | O_TRUNC, filePerms);
	if (destinyFd == -1){
		perror("Error opening destiny file");
		close(sourceFd);
		return -1;
	}

	while((numRead = read(sourceFd, buffer, MAX_BUFFER_SIZE)) > 0){
		ssize_t offset = 0;
		while (offset < numRead) {
			ssize_t written = write(destinyFd, buffer + offset, (size_t)(numRead - offset));
			if (written == -1){
				perror("Error writing to destiny file");
				close(sourceFd);
				close(destinyFd);
				return -1;
			}
			offset += written;
		}
	}

	if (numRead == -1){
		perror("Error reading source file");
		close(sourceFd);
		close(destinyFd);
		return -1;
	}
	if (close(sourceFd) == -1){
		perror("Error closing source file");
		close(destinyFd);
		return -1;
	}
	if (close(destinyFd) == -1){
		perror("Error closing destiny file");
		return -1;
	}

	return 0;
}


int copy_dir(const char *source_dir, const char *destiny_dir){
	DIR *dir = opendir(source_dir);
	if (dir == NULL){
		perror("Error opening source directory");
		return -1;
	}

	struct dirent *entry;
	while ((errno = 0, entry = readdir(dir)) != NULL) {
		if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
			continue;

		char source_path[MAX_PATH_SIZE];
		char destiny_path[MAX_PATH_SIZE];
		int numSource, numDestiny;

		numSource = snprintf(source_path, sizeof(source_path), "%s/%s", source_dir, entry->d_name);
		numDestiny = snprintf(destiny_path, sizeof(destiny_path), "%s/%s", destiny_dir, entry->d_name);
		if (numSource >= (int)sizeof(source_path) || numDestiny >= (int)sizeof(destiny_path)) {
			fprintf(stderr, "Path too long\n");
			closedir(dir);
			return -1;
		}

		struct stat status;
		if (stat(source_path, &status) == -1) {
			perror("Error status");
			closedir(dir);
			return -1;
		}

		if (S_ISDIR(status.st_mode)) {
			if (make_dir(destiny_path) != 0 || copy_dir(source_path, destiny_path) != 0) {
				closedir(dir);
				return -1;
			}
		} else if (S_ISREG(status.st_mode)) {
			if (copy_file(source_path, destiny_path) != 0) {
				closedir(dir);
				return -1;
			}
		}
	}

	if (errno != 0) {
		perror("Error reading directory");
		closedir(dir);
		return -1;
	}

	if (closedir(dir) == -1) {
		perror("Error closing directory");
		return -1;
	}
	return 0;
}

int make_dir(const char *path) {
    char tmp[MAX_PATH_SIZE];
    snprintf(tmp, sizeof(tmp), "%s", path);
    size_t len = strlen(tmp);
    if (len == 0) return 0;

    if (tmp[len - 1] == '/') {
        tmp[len - 1] = '\0';
    }

    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0777) != 0) {
                if (errno != EEXIST) {
                    return -1;
                }
            }
            *p = '/';
        }
    }
    
    if (mkdir(tmp, 0777) != 0) {
        if (errno != EEXIST) {
            return -1;
        }
    }
    return 0;
}

int spawn_all_vms(DataCenter *dc, Reservation *res) {
    char root_dir[MAX_PATH_SIZE] = "/tmp/CloudIST";
    if (make_dir(root_dir) != 0 || access(root_dir, W_OK | X_OK) != 0) {
        snprintf(root_dir, sizeof(root_dir), "/tmp/CloudIST-%d", (int)getuid());
        if (make_dir(root_dir) != 0) {
            fprintf(stderr, "Failed to create root directory for reservations.\n");
            return 1;
        }
    }

    char base_dir[MAX_PATH_SIZE];
    int len_base = snprintf(base_dir, sizeof(base_dir), "%s/%s", root_dir, res->id);
    if (len_base < 0 || (size_t)len_base >= sizeof(base_dir)) {
        fprintf(stderr, "Reservation path too long.\n");
        return 1;
    }

    if (make_dir(base_dir) != 0){
        fprintf(stderr, "Failed to create reservation directory.\n");
        return 1;
    }

    for (size_t i = 0; i < res->num_vms; i++) {
        VM *vm = res->vms[i];

        char vm_dir[MAX_PATH_SIZE];
        int len_vm = snprintf(vm_dir, sizeof(vm_dir), "%s/%s/%s", root_dir, res->id, vm->id);
        if (len_vm < 0 || (size_t)len_vm >= sizeof(vm_dir)) {
            fprintf(stderr, "VM path too long.\n");
            return 1;
        }

        if (make_dir(vm_dir) != 0) {
            fprintf(stderr, "Failed to create directory for VM %s.\n", vm->id);
            return 1;
        }

        if (copy_dir(vm->type->input_folder, vm_dir) != 0) {
            fprintf(stderr, "Failed to copy input folder for VM %s.\n", vm->id);
            return 1;
        }

        double cpu_percent = 100.0 * (double)vm->type->required.cpu * (double)dc->local_cores
            / ((double)vm->server->total.cpu * (double)dc->num_servers);

        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            return 1;
        }
        if (pid == 0) {
            spawn_vm_child(vm, vm_dir, cpu_percent);
        }

        vm->pid = pid;
        vm->state = VM_STATE_RUNNING;
    }

    return 0;
}

void wait_for_all_vms(Reservation *res) {
	for (size_t i = 0; i < res->num_vms; i++) {
		int status; // adicionado
    	waitpid(res->vms[i]->pid, &status, 0); // adicionado
		res->vms[i]->state = VM_STATE_TERMINATED;
	}
}

const char *vm_state_to_string(VMState state) {
    switch (state) {
        case VM_STATE_RESERVED:   return "RESERVED";
        case VM_STATE_RUNNING:    return "RUNNING";
        case VM_STATE_TERMINATED: return "TERMINATED";
        default:                  return "UNKNOWN";
    }
}

const char *res_state_to_string(ReservationState state) {
    switch (state) {
			case RES_STATE_PENDING:  return "PENDING";
			case RES_STATE_RUNNING:  return "RUNNING";
			case RES_STATE_FINISHED: return "FINISHED";
			default:                 return "UNKNOWN";
    }
}


/**
 * Removes a given VM from a Server and returns the resources.
 *
 * @param vm VM to be removed from server.
 */
static void removeVM(VM *vm) {
	Server *server = vm->server;
	resources_add(&server->available, vm->type->required);

	for(size_t i = 0; i < server->num_hosted_vms; i++){
		if (server->hosted_vms[i] == vm) {
			memmove(&server->hosted_vms[i],
				&server->hosted_vms[i + 1],
				(server->num_hosted_vms - i - 1) * sizeof(VM *));
			server->num_hosted_vms--;
			break;
		}
	}
}

/**
 * Destroys the VM in the position j of a given reservation and frees it.
 * 
 * @param r The reservation where to destroy the VM.
 * @param j The position of the VM to be destroyed.
 */
static void destroyVM(Reservation *r, size_t j) {
	VM *vm = r->vms[j];
	memmove(&r->vms[j], &r->vms[j + 1],
	        (r->num_vms - j - 1) * sizeof(VM *));
	r->num_vms--;
	free(vm);
}

void treatChild(DataCenter *dc, pid_t pid) {
	pthread_mutex_lock(&dc->lock);

	for (size_t i = 0; i < dc->num_reservations; i++) {
		Reservation *res = &dc->reservations[i];
		for (size_t j = 0; j < res->num_vms; j++) {
			if (res->vms[j]->pid != pid) continue;

			removeVM(res->vms[j]);
			destroyVM(res, j);

			if (res->num_vms == 0) {
				memmove(&dc->reservations[i], &dc->reservations[i + 1],
				        (dc->num_reservations - i - 1) * sizeof(Reservation));
				dc->num_reservations--;
			}
			pthread_mutex_unlock(&dc->lock);
			return;
		}
	}
	pthread_mutex_unlock(&dc->lock);
}

void collect_children(DataCenter *dc) {
	pid_t pid;
	int status;

	while ((pid = waitpid(-1, &status, WNOHANG)) > 0){
		treatChild(dc, pid);
	}
}

void process_file(DataCenter *dc, const char *path){
	int fd = open(path, O_RDONLY);

	//verifies if the file was opened successfully
	if (fd < 0){
		fprintf(stderr, "Failed to open input file %s\n", path);
		return;
	}

	// agora temos que ler o conteúdo do ficheiro para o switch

	int done = 0;
	while(!done){
		collect_children(dc);
		switch (get_next_command(fd)){
			case CMD_DEFINE: {
				VMType vmtype;

				if (parse_define(fd, &vmtype) != 0) {
					fprintf(stderr, "Invalid define command. See H (help) for usage.\n");
					continue;
				}

				pthread_mutex_lock(&dc->lock);
				int r = datacenter_define_VM(dc, &vmtype);
				pthread_mutex_unlock(&dc->lock);

				if (r != 0){
					fprintf(stderr, "Failed to define VM.\n");
					continue;
				}

				printf("VM successfully defined!\n");

				break;
			}

			case CMD_RESERVE: {
				Reservation reservation = {0};

				size_t num_items = parse_reserve(fd, &reservation, MAX_RESERVATIONS_ITEMS);

				if (num_items == 0) {
					fprintf(stderr, "Invalid reserve command. See H (help) for usage.\n");
					continue;
				}

				pthread_mutex_lock(&dc->lock);
				int r = datacenter_reserve(dc, &reservation);
				pthread_mutex_unlock(&dc->lock);

				if (r != 0){
					fprintf(stderr, "Failed to reserve VMs.\n");
					continue;
				}

				printf("Reservation made successfully!\n");

				break;
			}

			case CMD_EXECUTE: {
				char id[MAX_STRING_SIZE];

				if(parse_execute(fd, id) != 0){
					fprintf(stderr, "Invalid execute command. See H (help) for usage.\n");
					continue;
				}

				pthread_mutex_lock(&dc->lock);
				int r = datacenter_execute(dc, id);
				pthread_mutex_unlock(&dc->lock);

				if (r != 0){
					fprintf(stderr, "Failed to execute the reservation.\n");
					continue;
				}

				printf("Finished reservation execution!\n");

				break;
			}

			case CMD_LIST: {
				pthread_mutex_lock(&dc->lock);
				int r = datacenter_list(dc);
				pthread_mutex_unlock(&dc->lock);

				if (r != 0){
					fprintf(stderr, "Failed to list the VMs.\n");
					continue;
				}
				break;
			}

			case CMD_WAIT: {
				unsigned int delay;

				if(parse_wait(fd, &delay) != 0){
					fprintf(stderr, "Invalid wait command. See H (help) for usage.\n");
					continue;
				}

				datacenter_wait(delay);
				break;
			}

			case CMD_INVALID:
				fprintf(stderr, "Invalid Command. See H (help) for usage.\n");
				break;

			case CMD_HELP:	
				printf(
					"Spaces between arguments are allowed, but not after command end.\n"
					"Available commands:\n"
					" D <VM_TYPE_ID> <INPUT_FOLDER> <EXECUTABLE_PATH> <RAM_NEEDED> <DISK_NEEDED> <VCPU_NEEDED_COUNT>\n"
					" R <RESERVATION_ID> [<VM_TYPE_ID> <COUNT> <SERVER_ID>]+\n"
					" A <RESERVATION_ID>\n"
					" L\n"
					" E <DELAY_MS>\n"
					" H\n"
				);
				break;

			case CMD_EMPTY:
				break;

			case CMD_QUIT:
				break;
				
			case EOC:
				done = 1;
				/* datacenter_destroy(&dc); destroy the datacenter and free all allocated memory */
				break;
					
		}	
    }
	close(fd);
}

void release_reservation(DataCenter *dc, const char *reservation_id, unsigned int client_id) {
	pthread_mutex_lock(&dc->lock);

	for (size_t i = 0; i < dc->num_reservations; i++) {
		Reservation *reservation = &dc->reservations[i];

		if (strcmp(reservation->id, reservation_id) == 0 &&
			reservation->client_id == client_id &&
			reservation->state == RES_STATE_PENDING) {
				reservation_destroy(dc, reservation);
				break;
		}
	}
	pthread_mutex_unlock(&dc->lock);
}