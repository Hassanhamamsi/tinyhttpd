#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "server.h"
#include "utils.h"

int main(int argc, char *argv[])
{
    ServerConfig config;
    uint16_t port = DEFAULT_PORT;
    const char *root = "./www";

    if (argc > 3) {
        fprintf(stderr, "Usage: %s [port %d-%d] [document_root]\n", argv[0], MIN_PORT, MAX_PORT);
        return EXIT_FAILURE;
    }

    if (argc >= 2) {
        Error err = str_to_port(argv[1], &port);
        if (err != SUCCESS) {
            fprintf(stderr, "Invalid port '%s': %s\n", argv[1], error_to_string(err));
            return EXIT_FAILURE;
        }
    }
    if (argc == 3)
        root = argv[2];

    
    char real_root[PATH_MAX];
    if (realpath(root, real_root) == NULL) {
        perror("document root");
        return EXIT_FAILURE;
    }
    struct stat st;
    if (stat(real_root, &st) != 0 || !S_ISDIR(st.st_mode)) {
        fprintf(stderr, "document root is not a directory: %s\n", real_root);
        return EXIT_FAILURE;
    }

    config.port = port;
    if (safe_strncpy(config.root_dir, real_root, sizeof config.root_dir) != SUCCESS) {
        fprintf(stderr, "document root path too long\n");
        return EXIT_FAILURE;
    }

    return run_server(&config) == SUCCESS ? EXIT_SUCCESS : EXIT_FAILURE;
}
