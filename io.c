#include <errno.h>
#include <unistd.h>
#include "io.h"

int read_all(int fd, void *buf, size_t n){
    // a função lê todos os bytes do descritor fd para o buffer
    // em caso de erro, retorna -1, caso contrário retorna 0
    char *p = buf;
    size_t done = 0;
    while(done < n){
        ssize_t r = read(fd, p + done, n - done);
        if(r < 0){
            if (errno == EINTR) continue; //interrupted by a signal before it could complete
            return -1;
        }
        if(r == 0) return -1; //EOF
        done += (size_t) r;
    }
    return 0;
}

int write_all(int fd, const void *buf, size_t n){
    // a função escreve todos os bytes do buffer para o descritor fd
    // em caso de erro, retorna -1, caso contrário retorna 0
    const char *p = buf;
    size_t done = 0;
    while(done < n){
        ssize_t w = write(fd, p + done, n - done);
        if(w < 0){
            if (errno == EINTR) continue; //interrupted by a signal before it could complete
            return -1;
        }
        done += (size_t)w;
    }
    return 0;
}