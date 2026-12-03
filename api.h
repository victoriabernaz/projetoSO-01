#ifndef API_H
#define API_H

int cloudIst_connect(char const *req_pipe_path, char const *resp_pipe_path, char const *server_pipe_path, unsigned int client_id);

int cloudIst_disconnect(void);

#endif //API__H