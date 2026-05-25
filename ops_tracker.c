#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "analysis.h"
#include "parser.h"
#include "queue.h"
#include "report.h"
#include "socket_server.h"

static volatile sig_atomic_t g_stop = 0;

static void handle_signal(int signo)
{
    (void) signo;
    g_stop = 1;
}

static void install_signal_handlers(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}

typedef struct {
    tracker_context_t *ctx;
} thread_arg_t;

static int process_read_buffer(tracker_context_t *ctx, const char *chunk, size_t nbytes,
                               char *pending, size_t *pending_len)
{
    size_t i;
    for (i = 0; i < nbytes; i++) {
        char ch = chunk[i];
        if (*pending_len < MAX_LINE_LEN - 1) {
            pending[*pending_len] = ch;
            (*pending_len)++;
        }
        if (ch == '\n') {
            char *line;
            pending[*pending_len - 1] = '\0';
            line = strdup(pending);
            if (line == NULL) {
                return -1;
            }
            if (!queue_push(&ctx->queue, line, ctx->stop_flag)) {
                free(line);
                return 0;
            }
            *pending_len = 0;
            pending[0] = '\0';
        }
    }
    return 0;
}

static void *reader_thread(void *arg)
{
    thread_arg_t *thread_arg = (thread_arg_t *) arg;
    tracker_context_t *ctx = thread_arg->ctx;
    int fd = -1;
    off_t last_offset = 0;
    char buffer[4096];
    char pending[MAX_LINE_LEN];
    size_t pending_len = 0;

    memset(pending, 0, sizeof(pending));

    while (!*(ctx->stop_flag)) {
        struct stat st;

        if (fd == -1) {
            fd = open(ctx->live_log_path, O_RDONLY);
            if (fd == -1) {
                usleep(READER_POLL_INTERVAL_US);
                continue;
            }
        }

        if (stat(ctx->live_log_path, &st) == -1) {
            usleep(READER_POLL_INTERVAL_US);
            continue;
        }

        if (st.st_size < last_offset) {
            last_offset = 0;
            pending_len = 0;
            pending[0] = '\0';
        }

        if (st.st_size > last_offset) {
            ssize_t nread;
            if (lseek(fd, last_offset, SEEK_SET) == (off_t) -1) {
                break;
            }
            while (!*(ctx->stop_flag) && (nread = read(fd, buffer, sizeof(buffer))) > 0) {
                last_offset += nread;
                if (process_read_buffer(ctx, buffer, (size_t) nread, pending, &pending_len) != 0) {
                    break;
                }
                if (nread < (ssize_t) sizeof(buffer)) {
                    break;
                }
            }
        } else {
            usleep(READER_POLL_INTERVAL_US);
        }
    }

    if (pending_len > 0) {
        pending[pending_len] = '\0';
        if (pending[0] != '\0') {
            char *line = strdup(pending);
            if (line != NULL) {
                queue_push(&ctx->queue, line, ctx->stop_flag);
            }
        }
    }

    if (fd != -1) {
        close(fd);
    }
    queue_close(&ctx->queue);
    return NULL;
}

static void *analyzer_thread(void *arg)
{
    thread_arg_t *thread_arg = (thread_arg_t *) arg;
    tracker_context_t *ctx = thread_arg->ctx;
    char *line = NULL;
    log_entry_t entry;

    while (queue_pop(&ctx->queue, &line, ctx->stop_flag)) {
        if (parser_parse_line(line, &entry)) {
            pthread_mutex_lock(&ctx->data_mutex);
            analysis_update(&ctx->metrics, &ctx->current_incident, &ctx->last_incident,
                            &ctx->next_incident_id, &entry);
            pthread_mutex_unlock(&ctx->data_mutex);
        } else {
            pthread_mutex_lock(&ctx->data_mutex);
            ctx->metrics.invalid_logs++;
            pthread_mutex_unlock(&ctx->data_mutex);
        }
        free(line);
        line = NULL;
    }

    return NULL;
}

static void *report_thread(void *arg)
{
    thread_arg_t *thread_arg = (thread_arg_t *) arg;
    tracker_context_t *ctx = thread_arg->ctx;

    while (!*(ctx->stop_flag)) {
        metrics_t metrics_copy;
        incident_t current_copy;
        incident_t last_copy;
        int logged_version_copy;

        usleep(REPORT_INTERVAL_MS * 1000);

        pthread_mutex_lock(&ctx->data_mutex);
        metrics_copy = ctx->metrics;
        current_copy = ctx->current_incident;
        last_copy = ctx->last_incident;
        logged_version_copy = ctx->last_logged_incident_version;
        pthread_mutex_unlock(&ctx->data_mutex);

        report_write_summary_file(ctx->summary_path, &metrics_copy);
        report_update_incident_log(ctx->incident_path, &current_copy, &last_copy, &logged_version_copy);

        pthread_mutex_lock(&ctx->data_mutex);
        ctx->last_logged_incident_version = logged_version_copy;
        pthread_mutex_unlock(&ctx->data_mutex);
    }

    pthread_mutex_lock(&ctx->data_mutex);
    {
        metrics_t metrics_copy = ctx->metrics;
        incident_t current_copy = ctx->current_incident;
        incident_t last_copy = ctx->last_incident;
        int logged_version_copy = ctx->last_logged_incident_version;
        pthread_mutex_unlock(&ctx->data_mutex);
        report_write_summary_file(ctx->summary_path, &metrics_copy);
        report_update_incident_log(ctx->incident_path, &current_copy, &last_copy, &logged_version_copy);
        pthread_mutex_lock(&ctx->data_mutex);
        ctx->last_logged_incident_version = logged_version_copy;
    }
    pthread_mutex_unlock(&ctx->data_mutex);

    return NULL;
}

static void usage(const char *prog)
{
    fprintf(stderr, "Usage: %s <live_log_path> <port>\n", prog);
}

int main(int argc, char *argv[])
{
    tracker_context_t ctx;
    thread_arg_t thread_arg;
    pthread_t reader_tid;
    pthread_t analyzer_tid;
    pthread_t report_tid;
    pthread_t socket_tid;

    if (argc != 3) {
        usage(argv[0]);
        return 1;
    }

    memset(&ctx, 0, sizeof(ctx));
    snprintf(ctx.live_log_path, sizeof(ctx.live_log_path), "%s", argv[1]);
    ctx.server_port = atoi(argv[2]);
    ctx.stop_flag = &g_stop;
    ctx.next_incident_id = 1;

    install_signal_handlers();

    if (queue_init(&ctx.queue) != 0) {
        fprintf(stderr, "Failed to initialize queue\n");
        return 1;
    }
    if (pthread_mutex_init(&ctx.data_mutex, NULL) != 0) {
        fprintf(stderr, "Failed to initialize data mutex\n");
        queue_destroy(&ctx.queue);
        return 1;
    }

    analysis_init(&ctx.metrics, &ctx.current_incident, &ctx.last_incident);
    if (report_prepare_run_dir(&ctx, "reports") != 0) {
        fprintf(stderr, "Failed to prepare reports directory\n");
        pthread_mutex_destroy(&ctx.data_mutex);
        queue_destroy(&ctx.queue);
        return 1;
    }

    thread_arg.ctx = &ctx;

    if (pthread_create(&reader_tid, NULL, reader_thread, &thread_arg) != 0 ||
        pthread_create(&analyzer_tid, NULL, analyzer_thread, &thread_arg) != 0 ||
        pthread_create(&report_tid, NULL, report_thread, &thread_arg) != 0 ||
        pthread_create(&socket_tid, NULL, socket_server_thread, &ctx) != 0) {
        fprintf(stderr, "Failed to create threads\n");
        g_stop = 1;
        queue_close(&ctx.queue);
        pthread_mutex_destroy(&ctx.data_mutex);
        queue_destroy(&ctx.queue);
        return 1;
    }

    printf("ops_tracker started\n");
    printf("live log: %s\n", ctx.live_log_path);
    printf("socket port: %d\n", ctx.server_port);
    printf("report run dir: %s\n", ctx.run_dir);
    printf("Press Ctrl+C to stop.\n");

    while (!g_stop) {
        sleep(1);
    }

    queue_close(&ctx.queue);
    pthread_join(reader_tid, NULL);
    pthread_join(analyzer_tid, NULL);
    pthread_join(report_tid, NULL);
    pthread_join(socket_tid, NULL);

    pthread_mutex_destroy(&ctx.data_mutex);
    queue_destroy(&ctx.queue);

    printf("ops_tracker stopped\n");
    return 0;
}
