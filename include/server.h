#ifndef SERVER_H
#define SERVER_H

#include <stdint.h>
#include "utils.h"

#define DEFAULT_PORT      8080
#define BACKLOG           16
#define RECV_TIMEOUT_SEC  5

typedef struct {
    uint16_t port;
    char     root_dir[PATH_MAX];
} ServerConfig;

/* Return a file descriptor, or -1 on failure. */
int  create_socket   (uint16_t port);
int  start_listening (int socket_fd);
int  accept_connection(int server_fd);
void close_connection(int client_fd);

Error run_server(const ServerConfig *config);

#endif /* SERVER_H */
