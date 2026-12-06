//------------------------------------------------------------------------------
// Estava antes na função main, mas como não é usada em mais lado nenhum, decidimos comentar.
//------------------------------------------------------------------------------

/* typedef struct {
	DataCenter *dc;
	struct dirent **files;
	int num_files;
	const char *input_dir;
	int *next;                  // próximo ficheiro por processar (partilhado)
	pthread_mutex_t *next_lock; // protege o next
} ThreadData;

static void *thread(void *arg) {
	ThreadData *a = arg;

	for (;;) {
		pthread_mutex_lock(a->next_lock);
		int i = (*a->next)++;
		pthread_mutex_unlock(a->next_lock);

		if (i >= a->num_files)
			break;

		char path[MAX_PATH_SIZE];
		int n = snprintf(path, sizeof(path), "%s/%s", a->input_dir, a->files[i]->d_name);
		if (n >= (int)sizeof(path)) {
			fprintf(stderr, "Path too long\n");
			continue;
		}

		process_file(a->dc, path);
	}
	return NULL;
} */


//------------------------------------------------------------------------------
// Estava antes de Resources resources = { ... } na função main para ler os
// ficheiros de configuração do input_dir, mas como não é usada em mais lado nenhum, decidimos comentar.
//------------------------------------------------------------------------------

	/* printf("the input dir is: %s\n", input_dir); //test */
	// int num_files = 0;
	// struct dirent **files = read_input_files(input_dir, &num_files); // creates an array of pointers to struct dirent, each representing a valid configuration file in the input directory
	// if(num_files == 0 || files == NULL){
	//	fprintf(stderr, "Failed to read input files.\n");
	//	return 1;
	//}


//------------------------------------------------------------------------------
// Estava antes de int status; pid_t pid; while ((pid = wait(&status)) > 0) treatChild(&dc, pid);
// na função main para criar threads para processar os ficheiros de configuração do input_dir,
// mas como não é usada em mais lado nenhum, decidimos comentar.
//------------------------------------------------------------------------------

	/* int next = 0;
	pthread_mutex_t next_lock = PTHREAD_MUTEX_INITIALIZER;
	ThreadData args = { &dc, files, num_files, input_dir, &next, &next_lock };

	size_t nthreads = max_threads < (size_t)num_files ? max_threads : (size_t)num_files;
	pthread_t *threads = malloc(nthreads * sizeof(pthread_t));
	if (threads == NULL) {
		fprintf(stderr, "Failed to allocate threads.\n");
		return 1;
	}

	size_t created = 0;
	for (size_t t = 0; t < nthreads; t++) {
		if (pthread_create(&threads[t], NULL, thread, &args) != 0) {
			fprintf(stderr, "Failed to create thread.\n");
			break;
		}
		created++;
	}

	for (size_t t = 0; t < created; t++)
		pthread_join(threads[t], NULL);

	free(threads);

	free_input_files(files, num_files); // acrescentámos esta função para dar free dos ficheiros lidos do input_dir */