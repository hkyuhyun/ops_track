#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include "analysis.h"
#include "report.h"

static int ensure_dir(const char *path)
{
    struct stat st;

    if (stat(path, &st) == 0) {
        if (S_ISDIR(st.st_mode)) {
            return 0;
        }
        return -1;
    }

    if (mkdir(path, 0755) == -1 && errno != EEXIST) {
        return -1;
    }
    return 0;
}

int report_prepare_run_dir(tracker_context_t *ctx, const char *reports_root)
{
    time_t now;
    struct tm tm_now;
    char run_name[64];

    if (ctx == NULL || reports_root == NULL) {
        return -1;
    }

    if (ensure_dir(reports_root) != 0) {
        return -1;
    }

    now = time(NULL);
    localtime_r(&now, &tm_now);
    strftime(run_name, sizeof(run_name), "run_%Y%m%d_%H%M%S", &tm_now);

    snprintf(ctx->reports_root, sizeof(ctx->reports_root), "%s", reports_root);
    snprintf(ctx->run_dir, sizeof(ctx->run_dir), "%s/%s", reports_root, run_name);
    if (ensure_dir(ctx->run_dir) != 0) {
        return -1;
    }

    snprintf(ctx->summary_path, sizeof(ctx->summary_path), "%s/summary.txt", ctx->run_dir);
    snprintf(ctx->incident_path, sizeof(ctx->incident_path), "%s/incident.log", ctx->run_dir);
    return 0;
}

int report_write_summary_file(const char *summary_path, const metrics_t *metrics)
{
    char buffer[2048];
    int fd;
    ssize_t len;

    if (summary_path == NULL || metrics == NULL) {
        return -1;
    }

    analysis_format_summary(metrics, buffer, sizeof(buffer));
    len = (ssize_t) strlen(buffer);

    fd = open(summary_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd == -1) {
        return -1;
    }

    if (write(fd, buffer, (size_t) len) != len) {
        close(fd);
        return -1;
    }

    close(fd);
    return 0;
}

int report_update_incident_log(const char *incident_path, const incident_t *current_incident,
                               const incident_t *last_incident, int *last_logged_version)
{
    const incident_t *source = NULL;
    char buffer[2048];
    int fd;
    int version = 0;
    ssize_t len;

    if (incident_path == NULL || last_logged_version == NULL) {
        return -1;
    }

    if (current_incident != NULL && current_incident->active) {
        source = current_incident;
        version = current_incident->version;
    } else if (last_incident != NULL && last_incident->id != 0) {
        source = last_incident;
        version = last_incident->version;
    }

    if (source == NULL || version == *last_logged_version) {
        return 0;
    }

    analysis_format_incident(current_incident, last_incident, buffer, sizeof(buffer));
    len = (ssize_t) strlen(buffer);

    fd = open(incident_path, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd == -1) {
        return -1;
    }

    if (write(fd, "-----\n", 6) != 6 || write(fd, buffer, (size_t) len) != len) {
        close(fd);
        return -1;
    }

    close(fd);
    *last_logged_version = version;
    return 0;
}
