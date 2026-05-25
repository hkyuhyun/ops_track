/* 공통 상수, 자료형, 상태 등 공용 약속 */

// 중복 include 방지
#ifndef COMMON_H
#define COMMON_H

#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stddef.h>

#define MAX_LINE_LEN 1024 // 로그 한 줄 최대 길이
#define MAX_TIMESTAMP_LEN 128 // 시간 문자열 최대 길이
#define MAX_LEVEL_LEN 32 // 레벨 문자열 최대 길이
#define MAX_MESSAGE_LEN 768 // 파싱한 로그 메시지 최대 길이

#define QUEUE_CAPACITY 128 // 쓰레드 공유 버퍼 크기
#define WINDOW_SIZE 20 // 최근 상태 판단 기준 개수
#define REPORT_INTERVAL_MS 500 // report thread의 갱신 주기
#define READER_POLL_INTERVAL_US 100000 // (새 로그 입력없을때) reader thread의 휴식 시간
#define SOCKET_TIMEOUT_SEC 1 // socket server 갱신 시간

// state 분류 기준 (수정 가능)
#define HEALTHY_THRESHOLD 0.10
#define WARNING_THRESHOLD 0.30

typedef enum {
    LEVEL_UNKNOWN = 0, // 파싱 예외 처리
    LEVEL_NOTICE,
    LEVEL_WARN,
    LEVEL_ERROR
} log_level_t;

typedef enum {
    STATE_HEALTHY = 0,
    STATE_WARNING = 1,
    STATE_CRITICAL = 2
} service_state_t;

// 로그 파싱 결과를 담는 구조체
typedef struct {
    char timestamp[MAX_TIMESTAMP_LEN];
    char level[MAX_LEVEL_LEN];
    char message[MAX_MESSAGE_LEN];
    log_level_t level_enum;
} log_entry_t;

// 전체 통계 + 최근 상태 판단 정보를 담는 구조체
typedef struct {
    long total_logs;
    long notice_logs; // 정상 로그인데 알고있을만한 정보
    long warn_logs;
    long error_logs;
    long invalid_logs; // 파싱 실패 줄 개수
    long recent_valid_logs;
    long recent_error_logs;
    long recent_warn_logs;
    double current_error_ratio;
    service_state_t state; // 현재 상태 ex) warning
    char last_timestamp[MAX_TIMESTAMP_LEN];
    log_level_t recent_window[WINDOW_SIZE]; // 최근 n개의 level을 저장
    int window_index;
    int window_filled;
} metrics_t;


// incident 표현 구조체
typedef struct {
    int id; // 몇번째 incident인지 번호 지정
    int active;
    char start_time[MAX_TIMESTAMP_LEN];
    char end_time[MAX_TIMESTAMP_LEN];
    long total_logs;
    long error_logs;
    long warn_logs;
    char first_error_message[MAX_MESSAGE_LEN];
    char last_message[MAX_MESSAGE_LEN];
    int version; // 이미 기록된 incident인지 구분
} incident_t;

// reader thread와 analyzer thread 사이에서 로그 줄을 주고받는 큐 (reader와 analyzer의 속도차이 때문)
typedef struct {
    char *items[QUEUE_CAPACITY]; // 실제 문자열 포인터를 저장
    int head; // 다음에 꺼낼 위치
    int tail; // 다음에 넣을 위치
    int count; // 큐 안의 개수
    int closed;
    pthread_mutex_t mutex; // lock
    pthread_cond_t not_empty; // analyzer를 깨우는 조건변수
    pthread_cond_t not_full; // reader를 깨우는 조건변수
} line_queue_t;

// 전체 프로그램 상태를 한 구조체로 묶기
typedef struct {
    char live_log_path[PATH_MAX]; // 감시할 live.log 경로
    char reports_root[PATH_MAX]; // reports 루트 디렉토리 경로
    char run_dir[PATH_MAX]; // 현재 실행 결과 파일 저장 디렉토리 경로
    char summary_path[PATH_MAX]; // 현재 run에서 summary 파일 저장 경로
    char incident_path[PATH_MAX]; // 현재 run에서 incident log 저장 파일 경로
    int server_port; // socket 서버가 바인딩할 포트 번호

    volatile sig_atomic_t *stop_flag; // 종료 플래그

    line_queue_t queue;

    pthread_mutex_t data_mutex; // 분석 결과 보호 lock
    metrics_t metrics; // 전체 통계 상태
    incident_t current_incident;
    incident_t last_incident;
    int next_incident_id;
    int last_logged_incident_version; // incident를 파일에 기록했는지 추척하기 위한 값
} tracker_context_t;

#endif
