# Apache Error Log Incident Tracker (Final)

This final version uses a real Apache error log as input.

## 1. Prepare the sample file

If you already have `Apache.log` in this directory, create the demo sample with:

```bash
head -n 100 Apache.log > sample_apache.log
```

If you only have `Apache.tar.gz`, extract it first and then create the sample:

```bash
tar -xzf Apache.tar.gz
head -n 100 Apache.log > sample_apache.log
```

You can also use:

```bash
./prepare_sample.sh
```

## 2. Build

```bash
make
```

## 3. Run

Terminal 1:

```bash
./ops_tracker live.log 9090
```

Terminal 2:

```bash
./log_replayer sample_apache.log live.log 100
```

Terminal 3:

```bash
./ops_client summary 9090
./ops_client incident 9090
./ops_client state 9090
```

## 4. What it does

- `log_replayer` replays `sample_apache.log` into `live.log` line by line.
- `ops_tracker` incrementally tracks only the newly appended part of `live.log`.
- The tracker runs multiple threads:
  - reader thread
  - analyzer thread
  - report writer thread
  - socket server thread
- Reports are saved under:

```text
reports/run_YYYYMMDD_HHMMSS/
```

## 5. Socket commands

- `summary`
- `incident`
- `state`
- `help`

## 6. Files

- `Apache.log`: original real Apache error log
- `sample_apache.log`: first 100 lines extracted from `Apache.log`
- `live.log`: replay target file
- `reports/.../summary.txt`
- `reports/.../incident.log`
