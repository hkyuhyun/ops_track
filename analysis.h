#ifndef ANALYSIS_H
#define ANALYSIS_H

#include "common.h"

void analysis_init(metrics_t *metrics, incident_t *current_incident, incident_t *last_incident);
void analysis_update(metrics_t *metrics, incident_t *current_incident, incident_t *last_incident, int *next_incident_id,
                     const log_entry_t *entry);
const char *analysis_state_to_string(service_state_t state);
void analysis_format_summary(const metrics_t *metrics, char *buffer, size_t size);
void analysis_format_incident(const incident_t *current_incident, const incident_t *last_incident,
                              char *buffer, size_t size);
void analysis_format_state(const metrics_t *metrics, char *buffer, size_t size);

#endif
