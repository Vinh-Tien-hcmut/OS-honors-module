# Database Deadlock Simulator Design

## Architecture

```text
CSV Dataset
  -> Parser
  -> Transaction Model
  -> Scheduler
     -> Lock Manager / Basic 2PL
     -> Wait-for Graph
     -> Deadlock Detector
     -> Victim Selector
     -> Rollback / Restart
     -> Metrics Collector
  -> Logs + Metrics
```

## DBMS Inspiration

Design không copy một DBMS cụ thể, mà lấy các ý phù hợp cho phạm vi simulator.

```text
Core detection/recovery: MySQL/InnoDB-inspired eager deadlock detection
Victim policy: SQL Server-inspired priority/cost policy, using held locks as cost approximation
Timeout trade-off: PostgreSQL-inspired deadlock_timeout, optional/report discussion
```

Reference notes:

- MySQL/InnoDB: InnoDB có deadlock detection và rollback transaction victim để phá deadlock.
- SQL Server: SQL Server dùng deadlock priority trước, sau đó rollback cost, rồi tie-break nếu cần.
- PostgreSQL: PostgreSQL dùng `deadlock_timeout` để trì hoãn deadlock check, giảm check thừa nhưng tăng detection latency.

## Input Format

Dataset dùng format CSV theo đề:

```csv
time,txn_id,action,resource_id,lock_type
0,T1,lock,R1,X
1,T2,lock,R2,X
2,T1,lock,R2,X
3,T2,lock,R1,X
```

Supported:

```text
action: lock, unlock, commit(optional)
lock_type: X
priority config: optional separate CSV, default NORMAL = 0
```

Bản chính giữ format CSV 5 cột của đề và chỉ hỗ trợ `X-lock`. Mỗi dataset có thể đi kèm file config riêng `txn_id,deadlock_priority`; đa số config để `NORMAL = 0`, các dataset thí nghiệm victim policy mới override priority cụ thể.

## Transaction Model

Mỗi transaction là một “mini program” có actions[] riêng và pc riêng. Scheduler phải chạy theo từng transaction, không chỉ đọc từng dòng CSV một lần.

```c
typedef struct {
    char id[MAX_NAME];

    Event actions[MAX_EVENTS];
    int n_actions;
    int pc;

    TxnState state;
    TxnPhase phase;

    int start_time;
    int last_start_time;
    int end_time;
    int ready_at;

    int rollback_count;
    int restart_count;

    int deadlock_priority;
    int last_rollback_cost;

    int held[MAX_RESOURCE];
    int n_held;

    char waiting_for[MAX_NAME];
    int wait_start;
    int total_wait;
} Transaction;
```

`pc` phải nằm trong từng transaction, không được dùng global index.

```text
lock success -> pc++
lock blocked -> pc giữ nguyên
rollback -> pc = 0
commit -> pc >= n_actions hoặc gặp action commit
```

`deadlock_priority` dùng cho victim selection, mặc định là `NORMAL = 0` nếu không nạp priority config riêng.

`last_start_time` được cập nhật mỗi lần transaction restart để phục vụ debug/log và các phân tích phụ. Metric chính `completion_time` vẫn dùng `start_time` lần đầu để phản ánh cả chi phí rollback/restart.

## Transaction State

```c
typedef enum {
    TXN_ACTIVE,
    TXN_WAITING,
    TXN_COMMITTED,
    TXN_ABORTED,
    TXN_RESTARTED
} TxnState;
```

```text
ACTIVE      có thể chạy action tiếp theo
WAITING     đang bị block vì lock conflict
COMMITTED   đã hoàn thành
ABORTED     vừa bị rollback
RESTARTED   đã được schedule để chạy lại
```

## Basic 2PL

```c
typedef enum {
    PHASE_GROWING,
    PHASE_SHRINKING
} TxnPhase;
```

Rule:

```text
GROWING   được acquire lock
SHRINKING đã release lock, không được acquire lock mới
```

Enforce:

```text
txn_lock(): nếu phase = SHRINKING -> 2PL violation
txn_unlock(): set phase = SHRINKING
rollback/restart: set phase = GROWING
```

## Lock Manager

Bản chính chỉ có X-lock.

```c
typedef struct {
    char id[MAX_NAME];
    char owner[MAX_NAME];

    char wait_queue[MAX_TXN][MAX_NAME];
    int wq_head;
    int wq_tail;
} Resource;
```

Lock rule:

```text
resource free                 -> grant lock
resource owned by same txn     -> success
resource owned by another txn  -> block current txn
```

Khi block:

```text
state = TXN_WAITING
waiting_for = resource_id
wait_start = current_time
push txn vào wait_queue của resource
```

## Scheduler

Scheduler chạy theo transaction `pc`, không chạy global event một lần rồi kết thúc.

```text
for each time tick:
  for each transaction:
    if state is COMMITTED: skip
    if state is WAITING: skip
    if state is RESTARTED and current_time >= ready_at: state = ACTIVE
    if current_time < ready_at: skip

    action = actions[pc]
    execute action

    if action succeeds: pc++
    if action blocks: pc unchanged
    if pc >= n_actions: commit transaction
```

Không auto-commit transaction `ACTIVE` ở cuối simulation nếu transaction chưa chạy hết action.

`TXN_RESTARTED` chỉ là trạng thái chờ restart; khi `current_time >= ready_at`, scheduler chuyển transaction về `TXN_ACTIVE` rồi chạy lại từ `pc = 0`.

## Wait-for Graph

Node là transaction.

Edge:

```text
Ti -> Tj nếu Ti đang chờ resource do Tj giữ
```

Ví dụ:

```text
T1 chờ R2 do T2 giữ => T1 -> T2
```

Deadlock tồn tại khi wait-for graph có cycle.

## Deadlock Detection

Dùng DFS cycle detection theo hướng eager detection: check ngay sau khi transaction bị block.

Reference note: Core flow này lấy cảm hứng từ MySQL/InnoDB, nơi hệ thống phát hiện deadlock và rollback một transaction để phá vòng chờ.

Trigger detection sau mỗi lần lock request bị block.

```text
txn_lock(T, R):
  if R is free:
    grant
  else:
    block T
    build wait-for graph
    if cycle exists:
      choose victim
      rollback victim
```

Alternative để phân tích/report:

```text
PostgreSQL-inspired timeout mode:
  chỉ chạy deadlock detection nếu transaction đã chờ >= deadlock_timeout

Trade-off:
  eager detection  -> phát hiện nhanh hơn, overhead check cao hơn
  timeout detection -> ít check thừa hơn, deadlock thật bị phát hiện chậm hơn
```

Default của simulator vẫn là eager detection để bám sát yêu cầu đề.

## Victim Selection

Policy mặc định lấy cảm hứng từ SQL Server, nhưng giản lược cho simulator:

```text
1. Chọn transaction có deadlock_priority thấp nhất.
2. Nếu priority bằng nhau, chọn transaction đang giữ ít lock nhất.
3. Nếu vẫn hòa, chọn txn_id lớn hơn để deterministic.
```

Model đề xuất:

```text
deadlock_priority: LOW, NORMAL, HIGH hoặc numeric -10..10
held_locks_count: số lock transaction đang giữ
deterministic tie-break: dùng txn_id để kết quả ổn định khi test/debug
```

Lý do:

- Priority bảo vệ transaction quan trọng, ví dụ transaction `HIGH` ít bị rollback hơn `LOW`.
- Số lock đang giữ là approximation đơn giản cho rollback cost: giữ ít lock hơn thì thường rollback rẻ hơn.
- Tie-break bằng `txn_id` giúp kết quả deterministic, dễ test hơn random.

Trade-off:

- Cần thêm field `deadlock_priority` vào transaction.
- `held_locks_count` không phản ánh đầy đủ rollback cost như database thật.
- Không dùng random nên hơi khác SQL Server ở bước tie-break cuối, nhưng dễ demo và test hơn.

Alternative sát SQL Server hơn:

```text
1. priority thấp nhất
2. rollback_cost thấp nhất
3. random tie-break
```

Reference note: Policy này lấy cảm hứng từ SQL Server: SQL Server chọn deadlock victim theo deadlock priority trước, sau đó rollback cost, và nếu vẫn hòa thì chọn ngẫu nhiên. Simulator thay rollback cost bằng số lock đang giữ và thay random bằng `txn_id` để dễ test/debug.

## Rollback / Restart

Rollback phải reset transaction thật sự, không chỉ release lock rồi chạy tiếp.

```text
1. Log victim.
2. rollback_cost = victim.n_held trước khi release lock.
3. total_rollback_cost += rollback_cost.
4. victim.last_rollback_cost = rollback_cost.
5. Release toàn bộ lock victim đang giữ.
6. Remove victim khỏi tất cả wait queue.
7. Clear waiting_for.
8. wait_start = -1.
9. rollback_count++.
10. state = TXN_ABORTED.
11. pc = 0.
12. phase = PHASE_GROWING.
13. restart_count++.
14. last_start_time = current_time + 1.
15. ready_at = current_time + 1.
16. state = TXN_RESTARTED.
```

Unblock step:

```text
Sau khi victim release lock:
  - resource vừa được release phải wake/unblock transaction tiếp theo trong wait_queue nếu có.
  - transaction được unblock chuyển về TXN_ACTIVE.
  - transaction đó vẫn retry lại action lock tại pc hiện tại trong scheduler.
```

Không được tăng `pc` khi unblock, vì lock request cũ chưa được execute thành công bởi scheduler.

Sau đó scheduler chỉ chạy lại transaction khi:

```text
current_time >= ready_at
```

## Commit

Transaction commit khi:

```text
pc >= n_actions
```

Hoặc nếu support explicit commit:

```text
action = commit
```

Khi commit:

```text
release all locks
state = TXN_COMMITTED
end_time = current_time
```

## Metrics

Required metrics:

```text
rollbacks = tổng rollback_count của tất cả transaction
completed_transactions = số transaction có state = TXN_COMMITTED
completion_time = end_time - start_time
average_completion_time = avg(completion_time)
throughput = completed_transactions / total_simulation_time
```

Trong simulator này, `latency` được đo bằng `completion_time`. Dùng `start_time` lần đầu để completion time/latency phản ánh cả chi phí waiting, rollback và restart.

Rollback cost metrics:

```text
rollback_cost_per_rollback = victim.n_held tại thời điểm rollback
total_rollback_cost = tổng rollback_cost_per_rollback
average_rollback_cost = total_rollback_cost / rollbacks nếu rollbacks > 0
```

`rollback_cost_per_rollback` dùng số lock đang giữ làm approximation cho rollback cost, vì simulator không có transaction log hoặc số row modified thật như DBMS production.

Optional:

```text
deadlocks_detected
average_wait_time
deadlock_checks
```

## Logging

Log cần đủ rõ để debug và demo.

```text
GRANT
BLOCK
WAIT_FOR_EDGE
DEADLOCK_DETECTED
VICTIM_SELECTED
ROLLBACK
RELEASE
RESTART_SCHEDULED
UNBLOCK
COMMIT
2PL_VIOLATION
```

Ví dụ:

```text
t=0 GRANT T1 -> R1
t=1 GRANT T2 -> R2
t=2 BLOCK T1 waits for R2 owned by T2
t=3 BLOCK T2 waits for R1 owned by T1
t=3 DEADLOCK T1 -> T2 -> T1
t=3 VICTIM T2 rollback
t=3 RELEASE T2 -> R2
t=4 RESTART T2 pc=0 phase=GROWING
```

## Dataset Cases

Nên có tối thiểu:

```text
simple_deadlock.csv              T1 -> T2 -> T1, expect 1 rollback
no_deadlock.csv                  no cycle, expect 0 rollback
three_transaction_deadlock.csv   T1 -> T2 -> T3 -> T1, expect 1 rollback
explicit_unlock_2pl_violation.csv lock -> unlock -> lock, expect 2PL violation
high_contention.csv              nhiều txn tranh resource, dùng đo throughput/waiting
```

## File Impact

```text
deadlock.h
  - thêm TxnPhase
  - thêm actions[], n_actions, pc
  - thêm ready_at, restart_count
  - thêm deadlock_priority
  - thêm last_rollback_cost

parser / sim_core.c
  - parse CSV
  - gom event theo transaction.actions[]
  - validate action và lock_type = X
  - parse workload CSV 5 cột; priority nạp từ config riêng, default NORMAL = 0

simulation.c
  - scheduler chạy theo transaction.pc
  - TXN_RESTARTED + ready_at -> TXN_ACTIVE
  - transaction vừa được unblock retry action lock tại pc hiện tại
  - lock success -> pc++
  - lock block -> pc giữ nguyên
  - pc >= n_actions -> commit
  - bỏ auto-commit ACTIVE sai

twopl.c
  - txn_lock() check PHASE_SHRINKING
  - txn_unlock() set PHASE_SHRINKING

wfg.c
  - build wait-for graph
  - DFS detect cycle
  - rollback victim đúng semantics
  - cộng total_rollback_cost trước khi release lock victim

metrics.c
  - completion_time = end_time - start_time
  - latency = completion_time
  - throughput = completed / total_simulation_time
  - total_rollback_cost và average_rollback_cost
```

## Final Decisions

```text
Language: C
Input: CSV theo đề
Lock: X-lock only
Commit: implicit when pc >= n_actions, optional explicit commit supported
2PL: enforce GROWING/SHRINKING
Scheduler: per-transaction actions[] + pc
Detection: DFS after block
Victim: lowest deadlock_priority, then fewest held locks, then larger txn_id
Rollback: release all locks, pc=0, phase=GROWING, restart after 1 tick
Unblock: wake next waiter after release, retry lock in scheduler without pc++
Timeout: PostgreSQL-style deadlock_timeout is optional/report-only, not default
Metrics: rollbacks, completed, avg completion time, throughput
Rollback cost: victim.n_held at rollback time, report total and average rollback cost
Build/demo: Makefile + run.sh
```
