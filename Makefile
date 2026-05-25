CC = gcc
CFLAGS = -D_DEFAULT_SOURCE -Wall -Wextra -Werror -Wno-format-truncation -Wno-stringop-truncation -std=c11 -O2
LDFLAGS = -lpthread

COMMON_OBJS = parser.o analysis.o report.o queue.o socket_server.o

all: log_replayer ops_tracker ops_client

log_replayer: log_replayer.o
	$(CC) $(CFLAGS) -o $@ $^

ops_tracker: ops_tracker.o $(COMMON_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

ops_client: ops_client.o
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c common.h
	$(CC) $(CFLAGS) -c $<

sample:
	head -n 100 Apache.log > sample_apache.log

clean:
	rm -f *.o log_replayer ops_tracker ops_client live.log tracker.out client_summary.txt client_incident.txt
	rm -rf reports

.PHONY: all clean sample
