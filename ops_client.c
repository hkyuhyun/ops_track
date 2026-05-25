#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static void usage(const char *prog)
{
    fprintf(stderr, "Usage: %s <summary|incident|state|help> <port>\n", prog);
}

int main(int argc, char *argv[])
{
    int sockfd;
    struct sockaddr_in addr;
    char buffer[4096];
    const char *cmd;
    int port;
    ssize_t nread;

    if (argc != 3) {
        usage(argv[0]);
        return 1;
    }

    cmd = argv[1];
    port = atoi(argv[2]);

    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd == -1) {
        perror("socket");
        return 1;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t) port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (connect(sockfd, (struct sockaddr *) &addr, sizeof(addr)) == -1) {
        perror("connect");
        close(sockfd);
        return 1;
    }

    if (write(sockfd, cmd, strlen(cmd)) == -1 || write(sockfd, "\n", 1) == -1) {
        perror("write");
        close(sockfd);
        return 1;
    }

    while ((nread = read(sockfd, buffer, sizeof(buffer) - 1)) > 0) {
        buffer[nread] = '\0';
        printf("%s", buffer);
    }

    close(sockfd);
    return 0;
}
