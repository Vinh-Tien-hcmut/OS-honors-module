# Dev Task Split

Tài liệu này chia việc theo `docs/design.md`. Có 4 dev, chia theo hướng cân hơn:

```text
Dev 1: Parser + transaction/resource model
Dev 2: Lock manager + Basic 2PL
Dev 3: Wait-for graph + deadlock recovery
Dev 4: Scheduler + metrics + datasets/experiments
```

## Dev 1 — Parser + Transaction Model

Phụ trách chính:

- `src/deadlock.h`
- `src/sim_core.c`

Việc cần làm:

- Giữ struct/enum trong `deadlock.h` đồng bộ với `docs/design.md`.
- Parse CSV format của đề:

```csv
time,txn_id,action,resource_id,lock_type
```

- Support optional column:

```csv
time,txn_id,action,resource_id,lock_type,deadlock_priority
```

- Validate:
  - `lock_type` chỉ hỗ trợ `X`.
  - `action` chỉ nhận `lock`, `unlock`, `commit`.
  - `deadlock_priority` default `NORMAL = 0` nếu không có.
- Gom nhiều dòng cùng `txn_id` vào `Transaction.actions[]`.
- Tạo transaction/resource bằng helper:
  - `find_txn()`
  - `find_resource()`
  - `get_or_create_txn()`
  - `get_or_create_resource()`
  - `append_action()`
- Init transaction:
  - `state = TXN_ACTIVE`
  - `phase = PHASE_GROWING`
  - `pc = 0`
  - `ready_at = start_time`
  - `wait_start = -1`
  - `end_time = -1`

Deliverable:

- Dataset được load thành transaction scripts.
- `Simulator` có danh sách transaction/resource đúng để Dev 4 scheduler chạy.

## Dev 2 — Lock Manager + Basic 2PL

Phụ trách chính:

- `src/twopl.c`

Việc cần làm:

- Implement X-lock owner cho mỗi resource.
- Implement `held[]` và `n_held` trong transaction.
- Implement FIFO `wait_queue` cho resource.
- `txn_lock()`:
  - Nếu `txn.phase == PHASE_SHRINKING`, trả `LOCK_RESULT_2PL_VIOLATION`.
  - Nếu resource chưa có owner, grant lock.
  - Nếu resource owner là chính transaction, trả success.
  - Nếu owner là transaction khác, block current transaction.
- Khi block:
  - `state = TXN_WAITING`
  - `waiting_for = resource.id`
  - `wait_start = current_time`
  - push transaction vào `resource.wait_queue`
  - trả `LOCK_RESULT_BLOCKED`
- `txn_unlock()`:
  - Release lock nếu transaction đang giữ resource.
  - Clear resource owner.
  - Remove resource khỏi `txn.held[]`.
  - Set `txn.phase = PHASE_SHRINKING`.
  - Unblock transaction đầu wait queue hoặc để scheduler retry theo design.
- `txn_unlock_all()`:
  - Release toàn bộ locks khi commit/rollback.
  - Remove transaction khỏi mọi wait queue.
  - Clear `waiting_for` và `wait_start`.
- `txn_commit()`:
  - Release all locks.
  - Set `TXN_COMMITTED`.
  - Set `end_time` và `last_commit_time`.

Deliverable:

- Lock grant/block/release đúng.
- Basic 2PL violation detect được.
- Log rõ `GRANT`, `BLOCK`, `RELEASE`, `UNBLOCK`, `2PL_VIOLATION`, `COMMIT`.

## Dev 3 — Wait-for Graph + Deadlock Recovery

Phụ trách chính:

- `src/wfg.c`

Việc cần làm:

- `wfg_rebuild()`:
  - Clear graph.
  - Với mỗi transaction `WAITING`, lấy `waiting_for` resource.
  - Nếu resource có owner, add edge `waiting_txn -> owner_txn`.
  - Log `WAIT_FOR_EDGE Ti -> Tj`.
- `wfg_has_cycle()`:
  - Implement DFS cycle detection.
  - Fill `cycle[]` với transaction indexes trong cycle.
  - Set `cycle_len`.
- `select_victim()` theo policy đã chốt:

```text
1. lowest deadlock_priority
2. fewest held locks (n_held)
3. larger txn_id for deterministic tie-break
```

- `detect_and_resolve()`:
  - Increment `deadlock_checks`.
  - Rebuild WFG.
  - Nếu không có cycle, return `0`.
  - Nếu có cycle, increment `deadlocks_detected`.
  - Chọn victim.
  - Gọi `metrics_record_rollback()` trước khi release locks.
  - Release victim locks qua `txn_unlock_all()`.
  - Reset victim:
    - `pc = 0`
    - `phase = PHASE_GROWING`
    - `state = TXN_RESTARTED`
    - `ready_at = current_time + 1`
    - `rollback_count++`
    - `restart_count++`

Deliverable:

- `simple_deadlock` detect được cycle.
- Rollback đúng victim policy.
- Transaction bị rollback restart lại đúng semantics.

## Dev 4 — Scheduler + Metrics + Datasets/Experiments

Phụ trách chính:

- `src/simulation.c`
- `src/metrics.c`
- `data/*.csv`
- `Makefile`
- `run.sh`

Việc cần làm:

### Scheduler

- Implement discrete-time scheduler trong `run_simulation()`.
- Mỗi tick iterate toàn bộ transaction.
- Skip:
  - `TXN_COMMITTED`
  - `TXN_WAITING`
  - `TXN_ABORTED`
- Nếu `TXN_RESTARTED` và `current_time >= ready_at`, chuyển về `TXN_ACTIVE`.
- Nếu `current_time < ready_at`, skip.
- Execute action tại `txn.actions[txn.pc]`.
- Rule `pc`:
  - lock success -> `pc++`
  - lock blocked -> `pc` giữ nguyên, gọi `detect_and_resolve()`
  - unlock success -> `pc++`
  - commit explicit -> commit
  - `pc >= n_actions` -> implicit commit
- Stop khi all committed hoặc đạt `MAX_TICKS`.

### Metrics

- Implement:
  - `metrics_record_rollback()`
  - `metrics_finalize()`
  - `print_metrics()`
  - `save_metrics_csv()`
- Required metrics:
  - `rollbacks`
  - `completed_transactions`
  - `average_completion_time`
  - `throughput`
- Report-support metrics:
  - `average_latency`
  - `total_rollback_cost`
  - `average_rollback_cost`
  - `deadlocks_detected`
  - `deadlock_checks`
  - `average_wait_time`
- Formula:

```text
completion_time = end_time - start_time
latency = completion_time
throughput = completed / (last_commit_time - min_start_time + 1)
rollback_cost = victim.n_held before releasing locks
average_rollback_cost = total_rollback_cost / rollbacks
```

### Datasets + Demo

- Chuẩn hóa dataset tối thiểu:
  - `simple_deadlock.csv`
  - `no_deadlock.csv`
  - `three_transaction_deadlock.csv`
  - `explicit_unlock_2pl_violation.csv`
  - `high_contention.csv`
- Đảm bảo CLI/run script tạo được:
  - readable logs
  - metrics CSV
- Chuẩn bị experiment output cho report:
  - priority victim policy comparison
  - high-contention throughput/latency
  - optional timeout trade-off discussion nếu nhóm làm thêm

Deliverable:

- Scheduler nối được các module của Dev 1/2/3.
- Metrics đủ để viết report trade-off throughput/latency/rollback cost.
- Demo chạy được bằng `make run` hoặc `./run.sh` sau khi các module khác hoàn tất.
