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
src/main.c          CLI skeleton
src/sim_core.c      parser + transaction/resource model TODOs
src/twopl.c         lock manager + Basic 2PL TODOs
src/wfg.c           wait-for graph + detection/recovery TODOs
src/simulation.c    scheduler TODOs
src/metrics.c       metrics TODOs
docs/design.md      technical design decisions
docs/dev_tasks.md   4-dev task split
```

## Input Format

Base CSV format follows the assignment:

```csv
time,txn_id,action,resource_id,lock_type
0,T1,lock,R1,X
1,T2,lock,R2,X
2,T1,lock,R2,X
3,T2,lock,R1,X
```

Optional priority column:

```csv
time,txn_id,action,resource_id,lock_type,deadlock_priority
0,T1,lock,R1,X,NORMAL
1,T2,lock,R2,X,LOW
```

Supported values:

```text
action: lock, unlock, commit(optional)
lock_type: X only
deadlock_priority: LOW, NORMAL, HIGH, or numeric value
```

## Metrics To Implement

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

## Build Status

```bash
make all
./deadlock_sim data/simple_deadlock.csv logs/sim.log metrics/metrics.csv
```


