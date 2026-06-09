# 2PL Database Deadlock Simulator

Simulation of deadlock detection and recovery in a database system using **Two-Phase Locking (2PL)**. Built for the Operating Systems course — Topic 5: Database Deadlock.

## Overview

The simulator models concurrent transactions acquiring exclusive locks (X-lock) on shared resources. When a circular wait is detected via a **Wait-for Graph (WFG)** and DFS cycle detection, the system selects a victim transaction (youngest), rolls it back, and allows the remaining transactions to proceed.

```
T1 locks R1, then waits for R2
T2 locks R2, then waits for R1
        -> circular wait -> deadlock
        -> T2 chosen as victim (youngest)
        -> T2 rolled back, T1 unblocked
```

## Project Structure

```
.
├── src/
│   ├── deadlock.h      # Structs, enums, and all function prototypes
│   ├── main.c          # Entry point, CLI argument handling
│   ├── sim_core.c      # Simulator init, CSV loader, lookup helpers
│   ├── twopl.c         # 2PL lock/unlock/commit, FIFO wait queues
│   ├── wfg.c           # Wait-for Graph rebuild, DFS cycle detection
│   └── simulation.c    # Event loop, metrics, CSV export
├── data/
│   ├── dataset1_basic.csv       # 2-transaction deadlock
│   ├── dataset2_threeway.csv    # 3-way cycle
│   ├── dataset3_nodeadlock.csv  # No-deadlock baseline
│   └── dataset4_fiveway.csv     # 5-way cycle
├── Makefile
├── run.sh
└── README.md
```

## Requirements

- GCC (C11 support)
- GNU Make
- Linux / macOS / WSL

## Build

```bash
make all
```

Clean build artifacts:

```bash
make clean
```

## Usage

```bash
./deadlock_sim <dataset.csv> [log_file] [metrics_csv]
```

| Argument | Description | Default |
|---|---|---|
| `dataset.csv` | Input event file (required) | — |
| `log_file` | Detailed simulation trace | `simulation.log` |
| `metrics_csv` | Metrics output | `metrics.csv` |

### Run a single dataset

```bash
./deadlock_sim data/dataset1_basic.csv logs/sim1.log metrics/metrics1.csv
```

### Run all datasets at once

```bash
bash run.sh
# or
make run_all
```

## Input Format

CSV with 5 columns:

```
time,txn_id,action,resource_id,lock_type
0,T1,lock,R1,X
1,T2,lock,R2,X
2,T1,lock,R2,X
3,T2,lock,R1,X
```

| Column | Values | Description |
|---|---|---|
| `time` | integer | Logical time unit of the event |
| `txn_id` | string | Transaction identifier (e.g. `T1`) |
| `action` | `lock` / `unlock` / `commit` | Operation to perform |
| `resource_id` | string / `-` | Resource identifier; `-` for commit events |
| `lock_type` | `X` | Exclusive lock (only type supported) |

> Each event corresponds to one logical time unit. `waiting_time = current_time - request_time`.

## Output

### Console

```
2PL database deadlock simulator
Dataset: data/dataset1_basic.csv
Log: logs/sim1.log
Total transactions: 2
Committed: 2
Deadlocks detected: 1
Rollbacks: 1
Average completion time: 2.50
Average waiting time: 0.50
Throughput: 1.00
Metrics: metrics/metrics1.csv
```

### Simulation log (`.log`)

Full event-by-event trace showing grants, blocks, WFG state, detected cycles, victim selection, and rollbacks:

```
EVENT 0 t=0 T1 LOCK R1
  t=0 GRANT T1 -> R1

EVENT 3 t=3 T2 LOCK R1
  t=3 BLOCK T2 waits for R1 owned by T1
  WFG at t=3
    T1 -> T2
    T2 -> T1
  DEADLOCK cycle: T2 T1 T2
  VICTIM T2 rollback
  t=3 RELEASE T2 -> R2
  t=3 WAKE T1 now owns R2
  RESTART T2 at t=3
```

### Metrics CSV (`.csv`)

```
metric,value
total_transactions,2
committed,2
deadlocks_detected,1
rollbacks,1
avg_completion_time,2.50
avg_waiting_time,0.50
throughput,1.00

transaction,state,start_time,end_time,total_wait,rollbacks
T1,COMMITTED,0,4,1,0
T2,COMMITTED,1,4,0,1
```

## Metrics

| Metric | Description |
|---|---|
| `total_transactions` | Number of distinct transactions in the dataset |
| `committed` | Transactions that successfully committed |
| `deadlocks_detected` | Number of cycles found in the WFG |
| `rollbacks` | Number of victim aborts performed |
| `avg_completion_time` | Mean of `end_time - last_start_time` across committed transactions |
| `avg_waiting_time` | Mean cumulative time spent blocked, across committed transactions |
| `throughput` | `committed / total_transactions` |

## Datasets

### Small — 2 to 5 transactions (DS1–DS4)

| # | File | Txns | Description | Deadlocks |
|---|------|------|-------------|-----------|
| DS1 | `dataset1_basic.csv` | 2 | T1↔T2 mutual wait | 1 |
| DS2 | `dataset2_threeway.csv` | 3 | T1→T2→T3→T1 cycle | 1 |
| DS3 | `dataset3_nodeadlock.csv` | 3 | Sequential access, no cycle | 0 |
| DS4 | `dataset4_fiveway.csv` | 5 | T1→T2→T3→T4→T5→T1 cycle | 1 |

### Medium — 8 to 20 transactions (DS5–DS14)

| # | File | Txns | Description | Deadlocks |
|---|------|------|-------------|-----------|
| DS5  | `dataset5_cycle10.csv` | 10 | Single 10-way cycle | 1 |
| DS6  | `dataset6_multi_cycle20.csv` | 20 | 4 independent 5-way cycles | 4 |
| DS7  | `dataset7_mixed20.csv` | 20 | 10 clean + 1 cycle + 5 queued | 1 |
| DS8  | `dataset8_cycle15.csv` | 15 | Single 15-way cycle | 1 |
| DS9  | `dataset9_cascading20.csv` | 20 | 3 cascading deadlock groups | 3 |
| DS10 | `dataset10_cycles30.csv` | 30 | 6 independent 5-way cycles | 6 |
| DS11 | `dataset11_heavy30.csv` | 30 | 10 fast + 10-way cycle + 10 queued | 1 |
| DS12 | `dataset12_random20.csv` | 20 | Random interleaved (seed=42) | 4 |
| DS13 | `dataset13_partial8.csv` | 8 | 5 clean commits + 3-way deadlock | 1 |
| DS14 | `dataset14_star12.csv` | 12 | T1↔T2 deadlock + 10 clean commits | 1 |

### Large — 20 to 50 transactions (DS15–DS20)

| # | File | Txns | Description | Deadlocks |
|---|------|------|-------------|-----------|
| DS15 | `dataset15_cycles25.csv` | 25 | 5 independent 5-way cycles | 5 |
| DS16 | `dataset16_queue20.csv` | 20 | 20 txns competing on 2 hotspot resources | 0 |
| DS17 | `dataset17_chain20.csv` | 20 | Long wait chain — no cycle, no deadlock | 0 |
| DS18 | `dataset18_cycles40.csv` | 40 | 8 independent 5-way cycles | 8 |
| DS19 | `dataset19_repeat25.csv` | 25 | 3 repeated 5-way cycles + 10 clean | 3 |
| DS20 | `dataset20_cycles50.csv` | 50 | 10 independent 5-way cycles (max scale) | 10 |

### Scalability summary (all 20 datasets)

| DS | #Txn | #Events | Deadlocks | Rollbacks | Throughput | Avg completion | Avg wait |
|----|------|---------|-----------|-----------|------------|---------------|----------|
| DS1  |  2 |   4 |  1 |  1 | 1.00 |  2.50 |  0.50 |
| DS2  |  3 |   6 |  1 |  1 | 1.00 |  4.33 |  1.33 |
| DS3  |  3 |   7 |  0 |  0 | 1.00 |  3.33 |  1.00 |
| DS4  |  5 |  10 |  1 |  1 | 1.00 |  8.20 |  3.20 |
| DS5  | 10 |  20 |  1 |  1 | 1.00 | 18.10 |  8.10 |
| DS6  | 20 |  40 |  4 |  4 | 1.00 | 27.70 |  7.70 |
| DS7  | 20 |  45 |  1 |  1 | 1.00 | 13.30 |  4.85 |
| DS8  | 15 |  30 |  1 |  1 | 1.00 | 28.07 | 13.07 |
| DS9  | 20 |  44 |  3 |  3 | 1.00 | 22.95 | 10.80 |
| DS10 | 30 |  60 |  6 |  6 | 1.00 | 40.70 | 10.70 |
| DS11 | 30 |  70 |  1 |  1 | 1.00 | 26.03 | 16.40 |
| DS12 | 20 |  80 |  4 |  4 | 1.00 | 63.65 | 55.55 |
| DS13 |  8 |  16 |  1 |  1 | 1.00 |  4.75 |  0.50 |
| DS14 | 12 |  20 |  1 |  1 | 1.00 | 11.25 |  0.08 |
| DS15 | 25 |  50 |  5 |  5 | 1.00 | 34.20 |  9.20 |
| DS16 | 20 |  60 |  0 |  0 | 1.00 | 40.00 | 37.05 |
| DS17 | 20 |  59 |  0 |  0 | 1.00 | 39.00 | 18.05 |
| DS18 | 40 |  80 |  8 |  8 | 1.00 | 53.70 | 13.70 |
| DS19 | 25 |  50 |  3 |  3 | 1.00 | 26.92 | 12.72 |
| DS20 | 50 | 100 | 10 | 10 | 1.00 | 66.70 | 16.70 |

> All datasets achieve **throughput = 1.00** — the simulator successfully recovers from every deadlock and commits every transaction.


## How It Works

### Two-Phase Locking (2PL)

Each transaction follows two phases:
- **Growing phase** — may acquire new locks, may not release any.
- **Shrinking phase** — may release locks, may not acquire new ones.

Only exclusive (X-lock) locks are implemented. A resource can be held by at most one transaction at a time. Transactions that cannot acquire a lock are placed in a per-resource FIFO wait queue and set to `WAITING`.

### Deadlock Detection

After every lock request that results in a block, the simulator:

1. Rebuilds the **Wait-for Graph** — an edge `Ti → Tj` exists when `Ti` is waiting for a resource held by `Tj`.
2. Runs **DFS** to detect a cycle (`O(V + E)`).
3. If a cycle is found, selects the **youngest** transaction in the cycle as victim (highest `last_start_time` = least work done = cheapest rollback).

### Recovery

The victim transaction:
1. Releases all held locks (waking the next waiter in each resource's queue).
2. Is removed from all wait queues.
3. Has its state reset to `ACTIVE` with `last_start_time` updated to the current time.
4. Can re-request resources on subsequent events.

## Implementation Notes

- `copy_name()` is a `static inline` helper in `deadlock.h` shared by all translation units.
- DFS state (`visited`, `in_stack`, `parent`) is stack-allocated inside `wfg_has_cycle()` and passed into `dfs()` — no global mutable state.
- `avg_completion_time` uses `last_start_time` (restart time) rather than the original `start_time`, so restarted transactions reflect their actual final execution window.
- `finish_active_transactions()` continues the commit loop after each deadlock resolution, ensuring newly unblocked transactions are not skipped.

## Course Info

- **Course:** Operating Systems
- **Topic:** 5 — Database Deadlock: Detection and Recovery with Two-Phase Locking
- **Group:** 13
