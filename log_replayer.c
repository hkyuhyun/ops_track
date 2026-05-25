#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define LOCAL_MAX_LINE 2048

static void usage(const char *prog)
{
    fprintf(stderr, "Usage: %s <source_log> <live_log> <delay_ms>\n", prog);
}

int main(int argc, char *argv[])
{
    FILE *src;
    int dst_fd;
    char line[LOCAL_MAX_LINE];
    int delay_ms;

    if (argc != 4) {
        usage(argv[0]);
        return 1;
    }

    delay_ms = atoi(argv[3]);
    if (delay_ms < 0) {
        fprintf(stderr, "delay_ms must be >= 0\n");
        return 1;
    }

    src = fopen(argv[1], "r");
    if (src == NULL) {
        perror("fopen source");
        return 1;
    }

    dst_fd = open(argv[2], O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0644);
    if (dst_fd == -1) {
        perror("open live log");
        fclose(src);
        return 1;
    }

    while (fgets(line, sizeof(line), src) != NULL) {
        size_t len = strlen(line);
        if (write(dst_fd, line, len) != (ssize_t) len) {
            perror("write live log");
            close(dst_fd);
            fclose(src);
            return 1;
        }
        fsync(dst_fd);
        if (delay_ms > 0) {
            usleep((unsigned int) delay_ms * 1000U);
        }
    }

    close(dst_fd);
    fclose(src);
    return 0;
}
