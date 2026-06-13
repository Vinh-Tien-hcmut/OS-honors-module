# Database Deadlock Simulator

## Design Summary

```text
Core detection/recovery: MySQL/InnoDB-inspired eager detection
Victim policy: SQL Server-inspired priority/cost policy, simplified for simulator
Timeout trade-off: PostgreSQL-inspired deadlock_timeout, optional/report discussion
```

Default simulator flow:

```text
lock request bị block
-> build wait-for graph
-> detect cycle bằng DFS
-> chọn victim
-> rollback victim
-> release toàn bộ lock
-> unblock/retry các transaction đang chờ
-> restart victim sau 1 tick
```

## Project Structure

```text
src/deadlock.h      shared structs, enums, function prototypes
src/main.c          CLI entrypoint
src/sim_core.c      CSV parser + transaction/resource model
src/twopl.c         X-lock manager + Basic 2PL enforcement
src/wfg.c           wait-for graph + DFS detection + recovery
src/simulation.c    discrete-time scheduler
src/metrics.c       metrics collection/output
data/               workload CSV files using assignment format
configs/            optional transaction priority configs
docs/design.md      technical design decisions
docs/tasks.md       4-dev task split
```

## Input Format

Workload CSV follows the assignment format and stays 5-column:

```csv
time,txn_id,action,resource_id,lock_type
0,T1,lock,R1,X
1,T2,lock,R2,X
2,T1,lock,R2,X
3,T2,lock,R1,X
```

Supported values:

```text
action: lock, unlock, commit(optional)
lock_type: X only
```

Transaction priority is configured separately. Each dataset has a matching
`configs/datasetN_priorities.csv`; most transactions are `NORMAL` by default,
while priority experiments override selected transactions:

```csv
txn_id,deadlock_priority
T1,HIGH
T2,LOW
```

Supported priority values:

```text
deadlock_priority: LOW, NORMAL, HIGH, or numeric -10..10
```

## CLI

```bash
make all
./deadlock_sim <dataset.csv> [log_file] [metrics_csv] [priority_config.csv]
```

Examples:

```bash
./deadlock_sim data/dataset1_basic.csv logs/sim1.log metrics/metrics1.csv configs/dataset1_priorities.csv
./deadlock_sim data/dataset21_priority_victim.csv logs/sim21.log metrics/metrics21.csv configs/dataset21_priorities.csv
```

## Metrics

Required by assignment:

```text
rollbacks
completed_transactions
average_completion_time
throughput
```

Report-support metrics:

```text
average_latency = average_completion_time
total_rollback_cost
average_rollback_cost
deadlocks_detected
deadlock_checks
average_wait_time
```

Design definitions:

```text
completion_time = end_time - start_time
throughput = completed / (last_commit_time - min_start_time + 1)
rollback_cost = victim.n_held before releasing victim locks
```

## Run

```bash
make run       # dataset1 smoke test with output checks
make run_all   # all datasets through run.sh
./run.sh       # equivalent full demo script
```
