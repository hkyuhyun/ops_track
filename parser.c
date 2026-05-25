#include <stdio.h>
#include <string.h>
#include "parser.h"

// 실제 Apache 로그 문자열을 우리가 분류할 enum값으로 바꾸기
static log_level_t parse_level_enum(const char *level)
{
    if (strcmp(level, "notice") == 0 || strcmp(level, "info") == 0) {
        return LEVEL_NOTICE;
    }
    if (strcmp(level, "warn") == 0 || strcmp(level, "warning") == 0) {
        return LEVEL_WARN;
    }
    if (strcmp(level, "error") == 0 || strcmp(level, "crit") == 0 || strcmp(level, "alert") == 0) {
        return LEVEL_ERROR;
    }
    return LEVEL_UNKNOWN;
}

int parser_parse_line(const char *line, log_entry_t *entry)
{
    char timestamp[MAX_TIMESTAMP_LEN];
    char level[MAX_LEVEL_LEN];
    char message[MAX_MESSAGE_LEN];

    if (line == NULL || entry == NULL) {
        return 0;
    }

    memset(entry, 0, sizeof(*entry)); // 구조체 초기화

    if (sscanf(line, "[%127[^]]] [%31[^]]] %767[^\n]", timestamp, level, message) != 3) {
        return 0;
    }

    snprintf(entry->timestamp, sizeof(entry->timestamp), "%s", timestamp);
    snprintf(entry->level, sizeof(entry->level), "%s", level);
    snprintf(entry->message, sizeof(entry->message), "%s", message);
    entry->level_enum = parse_level_enum(entry->level);
    return 1;
}

const char *parser_level_to_string(log_level_t level)
{
    switch (level) {
        case LEVEL_NOTICE: return "notice";
        case LEVEL_WARN: return "warn";
        case LEVEL_ERROR: return "error";
        default: return "unknown";
    }
}
