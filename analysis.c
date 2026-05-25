#include <stdio.h>
#include <string.h>
#include "analysis.h"

// incident 구조체 비우기
static void incident_reset(incident_t *incident)
{
    if (incident == NULL) {
        return;
    }
    memset(incident, 0, sizeof(*incident));
}

// 현재 상태 판단을 위해 새 로그 1개를 최근 window에 반영
static void metrics_push_recent(metrics_t *metrics, log_level_t level)
{
    log_level_t old_level;
    int slot;

    if (metrics == NULL) {
        return;
    }

    // 최근 로그 개수가 window 크기 미만일때 
    if (metrics->window_filled < WINDOW_SIZE) {
        slot = metrics->window_filled;
        metrics->recent_window[slot] = level;
        metrics->window_filled++;
        metrics->recent_valid_logs++;
    } else {
        slot = metrics->window_index;
        old_level = metrics->recent_window[slot];
        if (old_level == LEVEL_ERROR) {
            metrics->recent_error_logs--;
        } else if (old_level == LEVEL_WARN) {
            metrics->recent_warn_logs--;
        }
        metrics->recent_window[slot] = level;
    }

    if (level == LEVEL_ERROR) {
        metrics->recent_error_logs++;
    } else if (level == LEVEL_WARN) {
        metrics->recent_warn_logs++;
    }

    metrics->window_index = (metrics->window_index + 1) % WINDOW_SIZE;

    if (metrics->recent_valid_logs > 0) {
        metrics->current_error_ratio = (double) metrics->recent_error_logs / (double) metrics->recent_valid_logs;
    } else {
        metrics->current_error_ratio = 0.0;
    }
}

static service_state_t classify_state(const metrics_t *metrics)
{
    if (metrics == NULL) {
        return STATE_HEALTHY;
    }

    if (metrics->current_error_ratio >= WARNING_THRESHOLD) {
        return STATE_CRITICAL;
    }
    if (metrics->current_error_ratio >= HEALTHY_THRESHOLD) {
        return STATE_WARNING;
    }
    return STATE_HEALTHY;
}

void analysis_init(metrics_t *metrics, incident_t *current_incident, incident_t *last_incident)
{
    if (metrics != NULL) {
        memset(metrics, 0, sizeof(*metrics));
        metrics->state = STATE_HEALTHY;
    }
    incident_reset(current_incident);
    incident_reset(last_incident);
}

void analysis_update(metrics_t *metrics, incident_t *current_incident, incident_t *last_incident, int *next_incident_id,
                     const log_entry_t *entry)
{
    service_state_t old_state;
    service_state_t new_state;

    if (metrics == NULL || current_incident == NULL || last_incident == NULL || next_incident_id == NULL || entry == NULL) {
        return;
    }

    metrics->total_logs++;
    snprintf(metrics->last_timestamp, sizeof(metrics->last_timestamp), "%s", entry->timestamp);

    switch (entry->level_enum) {
        case LEVEL_NOTICE:
            metrics->notice_logs++;
            metrics_push_recent(metrics, LEVEL_NOTICE);
            break;
        case LEVEL_WARN:
            metrics->warn_logs++;
            metrics_push_recent(metrics, LEVEL_WARN);
            break;
        case LEVEL_ERROR:
            metrics->error_logs++;
            metrics_push_recent(metrics, LEVEL_ERROR);
            break;
        default:
            metrics->invalid_logs++;
            break;
    }

    old_state = metrics->state;
    new_state = classify_state(metrics);
    metrics->state = new_state;

    if (!current_incident->active && new_state == STATE_CRITICAL) {
        incident_reset(current_incident);
        current_incident->id = (*next_incident_id)++;
        current_incident->active = 1;
        current_incident->version++;
        snprintf(current_incident->start_time, sizeof(current_incident->start_time), "%s", entry->timestamp);
        snprintf(current_incident->end_time, sizeof(current_incident->end_time), "%s", entry->timestamp);
        if (entry->level_enum == LEVEL_ERROR) {
            snprintf(current_incident->first_error_message, sizeof(current_incident->first_error_message), "%s", entry->message);
        }
    }

    if (current_incident->active) {
        current_incident->total_logs++;
        snprintf(current_incident->end_time, sizeof(current_incident->end_time), "%s", entry->timestamp);
        snprintf(current_incident->last_message, sizeof(current_incident->last_message), "%s", entry->message);
        current_incident->version++;

        if (entry->level_enum == LEVEL_ERROR) {
            current_incident->error_logs++;
            if (current_incident->first_error_message[0] == '\0') {
                snprintf(current_incident->first_error_message, sizeof(current_incident->first_error_message), "%s", entry->message);
            }
        } else if (entry->level_enum == LEVEL_WARN) {
            current_incident->warn_logs++;
        }
    }

    if (current_incident->active && old_state == STATE_CRITICAL && new_state != STATE_CRITICAL) {
        *last_incident = *current_incident;
        last_incident->active = 0;
        incident_reset(current_incident);
    }
}

const char *analysis_state_to_string(service_state_t state)
{
    switch (state) {
        case STATE_HEALTHY: return "HEALTHY";
        case STATE_WARNING: return "WARNING";
        case STATE_CRITICAL: return "CRITICAL";
        default: return "UNKNOWN";
    }
}

void analysis_format_summary(const metrics_t *metrics, char *buffer, size_t size)
{
    if (metrics == NULL || buffer == NULL || size == 0) {
        return;
    }

    snprintf(buffer, size,
             "SUMMARY\n"
             "total=%ld notice=%ld warn=%ld error=%ld invalid=%ld\n"
             "recent_valid=%ld recent_error=%ld recent_warn=%ld\n"
             "error_ratio=%.2f%% state=%s\n"
             "last_timestamp=%s\n",
             metrics->total_logs,
             metrics->notice_logs,
             metrics->warn_logs,
             metrics->error_logs,
             metrics->invalid_logs,
             metrics->recent_valid_logs,
             metrics->recent_error_logs,
             metrics->recent_warn_logs,
             metrics->current_error_ratio * 100.0,
             analysis_state_to_string(metrics->state),
             metrics->last_timestamp[0] ? metrics->last_timestamp : "N/A");
}

void analysis_format_incident(const incident_t *current_incident, const incident_t *last_incident,
                              char *buffer, size_t size)
{
    const incident_t *incident = NULL;

    if (buffer == NULL || size == 0) {
        return;
    }

    if (current_incident != NULL && current_incident->active) {
        incident = current_incident;
    } else if (last_incident != NULL && last_incident->id != 0) {
        incident = last_incident;
    }

    if (incident == NULL) {
        snprintf(buffer, size, "INCIDENT\nnone\n");
        return;
    }

    snprintf(buffer, size,
             "INCIDENT\n"
             "id=%d active=%d\n"
             "start=%s\n"
             "end=%s\n"
             "total=%ld error=%ld warn=%ld\n"
             "first_error=%s\n"
             "last_message=%s\n",
             incident->id,
             incident->active,
             incident->start_time[0] ? incident->start_time : "N/A",
             incident->end_time[0] ? incident->end_time : "N/A",
             incident->total_logs,
             incident->error_logs,
             incident->warn_logs,
             incident->first_error_message[0] ? incident->first_error_message : "N/A",
             incident->last_message[0] ? incident->last_message : "N/A");
}

void analysis_format_state(const metrics_t *metrics, char *buffer, size_t size)
{
    if (metrics == NULL || buffer == NULL || size == 0) {
        return;
    }

    snprintf(buffer, size,
             "STATE\n"
             "%s\n",
             analysis_state_to_string(metrics->state));
}
