#ifndef PARSER_H
#define PARSER_H

#include "common.h"

int parser_parse_line(const char *line, log_entry_t *entry); // 파싱하고 성공시 1 실패시 0 반환
const char *parser_level_to_string(log_level_t level); // level enum을 다시 문자열로 변환

#endif
