#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include "analysis.h"
#include "socket_server.h"

static void trim_newline(char *s)
{
    size_t n;
    if (s == NULL) {
        return;
    }
    n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t')) {
        s[n - 1] = '\0';
        n--;
    }
}

static void build_response(tracker_context_t *ctx, const char *cmd, char *response, size_t size)
{
    metrics_t metrics_copy;
    incident_t current_copy;
    incident_t last_copy;

    pthread_mutex_lock(&ctx->data_mutex);
    metrics_copy = ctx->metrics;
    current_copy = ctx->current_incident;
    last_copy = ctx->last_incident;
    pthread_mutex_unlock(&ctx->data_mutex);

    if (strcmp(cmd, "summary") == 0) {
        analysis_format_summary(&metrics_copy, response, size);
    } else if (strcmp(cmd, "incident") == 0) {
        analysis_format_incident(&current_copy, &last_copy, response, size);
    } else if (strcmp(cmd, "state") == 0) {
        analysis_format_state(&metrics_copy, response, size);
    } else if (strcmp(cmd, "help") == 0) {
        snprintf(response, size, "COMMANDS\nsummary\nincident\nstate\nhelp\n");
    } else {
        snprintf(response, size, "ERROR\nunknown command: %s\n", cmd);
    }
}

void *socket_server_thread(void *arg)
{
    tracker_context_t *ctx = (tracker_context_t *) arg;
    int server_fd = -1;
    int client_fd = -1;
    int opt = 1;
    struct sockaddr_in addr;
    fd_set readfds;
    struct timeval tv;

    if (ctx == NULL) {
        return NULL;
    }

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket");
        return NULL;
    }

    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t) ctx->server_port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (bind(server_fd, (struct sockaddr *) &addr, sizeof(addr)) == -1) {
        perror("bind");
        close(server_fd);
        return NULL;
    }

    if (listen(server_fd, 8) == -1) {
        perror("listen");
        close(server_fd);
        return NULL;
    }

    while (!*(ctx->stop_flag)) {
        FD_ZERO(&readfds);
        FD_SET(server_fd, &readfds);
        tv.tv_sec = SOCKET_TIMEOUT_SEC;
        tv.tv_usec = 0;

        if (select(server_fd + 1, &readfds, NULL, NULL, &tv) <= 0) {
            continue;
        }

        client_fd = accept(server_fd, NULL, NULL);
        if (client_fd == -1) {
            continue;
        }

        {
            char command[128] = {0};
            char response[4096] = {0};
            ssize_t nread = read(client_fd, command, sizeof(command) - 1);
            if (nread > 0) {
                command[nread] = '\0';
                trim_newline(command);
                build_response(ctx, command, response, sizeof(response));
                write(client_fd, response, strlen(response));
            }
        }
        close(client_fd);
        client_fd = -1;
    }

    if (client_fd != -1) {
        close(client_fd);
    }
    close(server_fd);
    return NULL;
}
