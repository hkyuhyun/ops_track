#ifndef REPORT_H
#define REPORT_H

#include "common.h"

int report_prepare_run_dir(tracker_context_t *ctx, const char *reports_root);
int report_write_summary_file(const char *summary_path, const metrics_t *metrics);
int report_update_incident_log(const char *incident_path, const incident_t *current_incident,
                               const incident_t *last_incident, int *last_logged_version);

#endif
