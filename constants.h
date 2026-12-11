#include <sys/types.h>

#define MAX_STRING_SIZE        40
#define MAX_PATH_SIZE          1024
#define MAX_BUFFER_SIZE        4096

#define MAX_VM_TYPES           128
#define MAX_VM_ID_STRING       (MAX_STRING_SIZE + 4) // 4 = "_" + 3 digits
#define MAX_HOSTED_VMS         128

#define MAX_RESERVATIONS       256
#define MAX_RESERVATIONS_ITEMS 32
#define MAX_RESERVATION_VMS    128

#define MAX_FIFO_NAME_SIZE     40 //a contar com o '\0'
#define MAX_CONNECT_MSG_SIZE   2*MAX_FIFO_NAME_SIZE + 1 + sizeof(unsigned int) + sizeof(pid_t)
#define MAX_CONNECT_RESP_SIZE  1 + 3*sizeof(size_t) + sizeof(double)

#define OP_DISCONNECT          2
#define OP_DEFINE              3
#define OP_RESERVE             4
#define OP_RUN                 5
#define OP_LIST                6