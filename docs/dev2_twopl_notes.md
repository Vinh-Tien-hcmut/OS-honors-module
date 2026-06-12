# Dev 2 Draft Notes — Lock Manager + Basic 2PL

File này là nháp hướng dẫn Dev 2 implement `src/twopl.c`. Đọc kèm `docs/design.md` và `src/deadlock.h`.

## Scope Của Dev 2

Dev 2 chỉ phụ trách lock manager và Basic 2PL:

```c
LockResult txn_lock(Simulator *s, int txn_index, int resource_index, int time);
void txn_unlock(Simulator *s, int txn_index, int resource_index, int time);
void txn_unlock_all(Simulator *s, int txn_index, int time);
void txn_commit(Simulator *s, int txn_index, int time);
```

Không làm:

```text
parser CSV        -> Dev 1
scheduler pc++    -> Dev 4
WFG/deadlock DFS  -> Dev 3
victim rollback   -> Dev 3
metrics finalize  -> Dev 4
```

## Struct Cần Hiểu

### Transaction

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

Dev 2 dùng nhiều nhất:

```text
id              transaction id, ví dụ T1
state           ACTIVE / WAITING / COMMITTED / ...
phase           GROWING / SHRINKING
held[]          danh sách resource index đang giữ lock
n_held          số resource đang giữ
waiting_for     resource id đang chờ
wait_start      tick bắt đầu chờ
total_wait      tổng thời gian bị block
```

### Resource

```c
typedef struct {
    char id[MAX_NAME];
    char owner[MAX_NAME];

    char wait_queue[MAX_TXN][MAX_NAME];
    int wq_head;
    int wq_tail;
} Resource;
```

Ý nghĩa:

```text
id          resource id, ví dụ R1
owner       transaction id đang giữ X-lock; rỗng nghĩa là free
wait_queue  FIFO queue chứa txn_id đang chờ resource này
wq_head     index đầu queue
wq_tail     index cuối queue
```

## Basic 2PL Rule

```text
PHASE_GROWING:
  transaction được acquire lock.

PHASE_SHRINKING:
  transaction đã release ít nhất một lock.
  transaction không được acquire lock mới.
```

Do đó:

```text
txn_lock(): nếu phase == PHASE_SHRINKING -> 2PL violation
txn_unlock(): khi release lock -> phase = PHASE_SHRINKING
rollback/restart: Dev 3 sẽ reset phase = PHASE_GROWING
```

## Lock Rule

Vì project chỉ có X-lock:

```text
resource free:
  grant lock

resource owned by same transaction:
  success, không cần add duplicate

resource owned by another transaction:
  block current transaction
```

## Important Boundaries

Dev 2 **không được tăng `pc`**.

```text
lock success -> Dev 4 scheduler tăng pc
lock blocked -> Dev 4 giữ pc nguyên
unlock success -> Dev 4 scheduler tăng pc
```

Dev 2 **không gọi deadlock detection**.

```text
txn_lock() trả LOCK_RESULT_BLOCKED
Dev 4 scheduler thấy BLOCKED thì gọi detect_and_resolve()
```

Dev 2 **không chọn victim**.

```text
victim selection là Dev 3 trong wfg.c
```

## Helper Nên Viết Trong `twopl.c`

Nên viết static helper để code sạch hơn.

### 1. Check Transaction Đang Giữ Resource Không

```c
static int txn_holds_resource(const Transaction *txn, int resource_index)
{
    for (int i = 0; i < txn->n_held; i++) {
        if (txn->held[i] == resource_index) {
            return 1;
        }
    }
    return 0;
}
```

### 2. Add Resource Vào `held[]`

```c
static void txn_add_lock(Transaction *txn, int resource_index)
{
    if (txn_holds_resource(txn, resource_index)) {
        return;
    }

    if (txn->n_held >= MAX_RESOURCE) {
        // Có thể fprintf(stderr, ...), hoặc log lỗi.
        return;
    }

    txn->held[txn->n_held++] = resource_index;
}
```

### 3. Remove Resource Khỏi `held[]`

```c
static void txn_remove_lock(Transaction *txn, int resource_index)
{
    for (int i = 0; i < txn->n_held; i++) {
        if (txn->held[i] == resource_index) {
            txn->held[i] = txn->held[txn->n_held - 1];
            txn->n_held--;
            return;
        }
    }
}
```

Có thể remove bằng swap với phần tử cuối vì thứ tự `held[]` không quan trọng.

### 4. Check Queue Đã Có Transaction Chưa

Tránh push trùng một transaction vào wait queue nhiều lần.

```c
static int wait_queue_contains(const Resource *resource, const char *txn_id)
{
    for (int i = resource->wq_head; i < resource->wq_tail; i++) {
        if (strcmp(resource->wait_queue[i], txn_id) == 0) {
            return 1;
        }
    }
    return 0;
}
```

### 5. Push Vào Wait Queue

```c
static void wait_queue_push(Resource *resource, const char *txn_id)
{
    if (wait_queue_contains(resource, txn_id)) {
        return;
    }

    if (resource->wq_tail >= MAX_TXN) {
        // Queue đầy. Có thể log lỗi.
        return;
    }

    copy_name(resource->wait_queue[resource->wq_tail], txn_id);
    resource->wq_tail++;
}
```

### 6. Pop Wait Queue

```c
static int wait_queue_pop(Resource *resource, char *txn_id)
{
    if (resource->wq_head >= resource->wq_tail) {
        return 0;
    }

    copy_name(txn_id, resource->wait_queue[resource->wq_head]);
    resource->wq_head++;

    if (resource->wq_head == resource->wq_tail) {
        resource->wq_head = 0;
        resource->wq_tail = 0;
    }

    return 1;
}
```

### 7. Remove Một Transaction Khỏi Một Queue

Dùng khi rollback victim để xóa nó khỏi tất cả wait queue.

```c
static void wait_queue_remove(Resource *resource, const char *txn_id)
{
    int write = resource->wq_head;

    for (int read = resource->wq_head; read < resource->wq_tail; read++) {
        if (strcmp(resource->wait_queue[read], txn_id) != 0) {
            if (write != read) {
                copy_name(resource->wait_queue[write], resource->wait_queue[read]);
            }
            write++;
        }
    }

    resource->wq_tail = write;

    if (resource->wq_head == resource->wq_tail) {
        resource->wq_head = 0;
        resource->wq_tail = 0;
    }
}
```

### 8. Remove Transaction Khỏi Tất Cả Wait Queue

```c
static void remove_from_all_wait_queues(Simulator *s, const char *txn_id)
{
    for (int i = 0; i < s->n_resources; i++) {
        wait_queue_remove(&s->resources[i], txn_id);
    }
}
```

### 9. Unblock Next Waiter

Khi resource release, wake transaction đầu queue nếu có.

Quan trọng:

```text
Unblock không có nghĩa là grant lock ngay.
Unblock chỉ chuyển transaction về ACTIVE để scheduler retry lại action lock tại pc hiện tại.
Không tăng pc.
```

Mã giả:

```c
static void unblock_next_waiter(Simulator *s, int resource_index, int time)
{
    Resource *resource = &s->resources[resource_index];
    char txn_id[MAX_NAME];

    if (!wait_queue_pop(resource, txn_id)) {
        return;
    }

    int txn_index = find_txn(s, txn_id);
    if (txn_index < 0) {
        return;
    }

    Transaction *txn = &s->txns[txn_index];

    if (txn->state == TXN_WAITING && strcmp(txn->waiting_for, resource->id) == 0) {
        if (txn->wait_start >= 0) {
            txn->total_wait += time - txn->wait_start;
        }

        txn->state = TXN_ACTIVE;
        txn->waiting_for[0] = '\0';
        txn->wait_start = -1;

        // Không tăng pc ở đây.
        // Scheduler sẽ retry lại lock action hiện tại.
    }
}
```

## Implement `txn_lock()`

### Mục Tiêu

`txn_lock()` xử lý request X-lock.

Signature:

```c
LockResult txn_lock(Simulator *s, int txn_index, int resource_index, int time);
```

### Mã Giả

```text
txn_lock(s, txn_index, resource_index, time):
  txn = s->txns[txn_index]
  resource = s->resources[resource_index]

  if resource.owner == txn.id:
    return LOCK_RESULT_GRANTED

  if txn.phase == PHASE_SHRINKING:
    log 2PL_VIOLATION
    return LOCK_RESULT_2PL_VIOLATION

  if resource.owner is empty:
    resource.owner = txn.id
    add resource_index to txn.held
    log GRANT
    return LOCK_RESULT_GRANTED

  txn.state = TXN_WAITING
  txn.waiting_for = resource.id
  if txn.wait_start < 0:
    txn.wait_start = time
  push txn.id into resource.wait_queue
  log BLOCK
  return LOCK_RESULT_BLOCKED
```

### C-like Draft

```c
LockResult txn_lock(Simulator *s, int txn_index, int resource_index, int time)
{
    Transaction *txn = &s->txns[txn_index];
    Resource *resource = &s->resources[resource_index];

    if (strcmp(resource->owner, txn->id) == 0) {
        return LOCK_RESULT_GRANTED;
    }

    if (txn->phase == PHASE_SHRINKING) {
        // log 2PL_VIOLATION
        return LOCK_RESULT_2PL_VIOLATION;
    }

    if (resource->owner[0] == '\0') {
        copy_name(resource->owner, txn->id);
        txn_add_lock(txn, resource_index);
        // log GRANT
        return LOCK_RESULT_GRANTED;
    }

    txn->state = TXN_WAITING;
    copy_name(txn->waiting_for, resource->id);
    if (txn->wait_start < 0) {
        txn->wait_start = time;
    }
    wait_queue_push(resource, txn->id);
    // log BLOCK
    return LOCK_RESULT_BLOCKED;
}
```

## Implement `txn_unlock()`

### Mục Tiêu

Release một resource nếu transaction đang giữ lock đó.

Signature:

```c
void txn_unlock(Simulator *s, int txn_index, int resource_index, int time);
```

### Mã Giả

```text
txn_unlock(s, txn_index, resource_index, time):
  txn = s->txns[txn_index]
  resource = s->resources[resource_index]

  if resource.owner != txn.id:
    return

  resource.owner = empty
  remove resource_index from txn.held
  txn.phase = PHASE_SHRINKING
  log RELEASE

  unblock_next_waiter(s, resource_index, time)
```

### C-like Draft

```c
void txn_unlock(Simulator *s, int txn_index, int resource_index, int time)
{
    Transaction *txn = &s->txns[txn_index];
    Resource *resource = &s->resources[resource_index];

    if (strcmp(resource->owner, txn->id) != 0) {
        return;
    }

    resource->owner[0] = '\0';
    txn_remove_lock(txn, resource_index);
    txn->phase = PHASE_SHRINKING;

    // log RELEASE
    unblock_next_waiter(s, resource_index, time);
}
```

## Implement `txn_unlock_all()`

### Mục Tiêu

Release toàn bộ locks của transaction. Dùng khi commit hoặc rollback.

Signature:

```c
void txn_unlock_all(Simulator *s, int txn_index, int time);
```

### Mã Giả

```text
txn_unlock_all(s, txn_index, time):
  txn = s->txns[txn_index]

  while txn.n_held > 0:
    resource_index = txn.held[txn.n_held - 1]
    txn_unlock(s, txn_index, resource_index, time)

  remove txn.id from all wait queues
  txn.waiting_for = empty
  txn.wait_start = -1
```

### C-like Draft

```c
void txn_unlock_all(Simulator *s, int txn_index, int time)
{
    Transaction *txn = &s->txns[txn_index];

    while (txn->n_held > 0) {
        int resource_index = txn->held[txn->n_held - 1];
        txn_unlock(s, txn_index, resource_index, time);
    }

    remove_from_all_wait_queues(s, txn->id);
    txn->waiting_for[0] = '\0';
    txn->wait_start = -1;
}
```

## Implement `txn_commit()`

### Mục Tiêu

Commit transaction và release locks.

Signature:

```c
void txn_commit(Simulator *s, int txn_index, int time);
```

### Mã Giả

```text
txn_commit(s, txn_index, time):
  txn = s->txns[txn_index]

  if txn.state == TXN_WAITING:
    return

  txn_unlock_all(s, txn_index, time)
  txn.state = TXN_COMMITTED
  txn.end_time = time
  s->last_commit_time = time
  log COMMIT
```

### C-like Draft

```c
void txn_commit(Simulator *s, int txn_index, int time)
{
    Transaction *txn = &s->txns[txn_index];

    if (txn->state == TXN_WAITING) {
        return;
    }

    txn_unlock_all(s, txn_index, time);
    txn->state = TXN_COMMITTED;
    txn->end_time = time;
    s->last_commit_time = time;

    // log COMMIT
}
```

## Logging Nên Có

Tạm thời có thể dùng `printf`, sau này nếu thêm log file thì đổi sang `fprintf(log, ...)`.

Các log nên có:

```text
t=0 GRANT T1 -> R1
t=2 BLOCK T1 waits for R2 owned by T2
t=3 RELEASE T2 -> R2
t=3 UNBLOCK T1 retry R2
t=4 COMMIT T1
t=5 2PL_VIOLATION T1 tried to lock R2 after unlock
```

## Test Tay Cho Dev 2

Khi Dev 1/4 chưa xong, có thể test bằng cách tự tạo `Simulator` trong một file scratch hoặc chờ integration.

Case cần pass:

### Case 1: Grant Lock

```text
T1 lock R1
expect:
  R1.owner = T1
  T1.held contains R1
  result = GRANTED
```

### Case 2: Same Owner Lock

```text
T1 lock R1
T1 lock R1 again
expect:
  result = GRANTED
  T1.n_held không tăng duplicate
```

### Case 3: Block

```text
T1 lock R1
T2 lock R1
expect:
  result = BLOCKED
  T2.state = WAITING
  T2.waiting_for = R1
  R1.wait_queue contains T2
```

### Case 4: Unlock + Unblock

```text
T1 lock R1
T2 waits R1
T1 unlock R1
expect:
  R1.owner empty
  T2.state = ACTIVE
  T2.pc unchanged
  T2 will retry lock R1 in scheduler
```

### Case 5: 2PL Violation

```text
T1 lock R1
T1 unlock R1
T1 lock R2
expect:
  LOCK_RESULT_2PL_VIOLATION
```

### Case 6: Commit

```text
T1 lock R1
T1 lock R2
T1 commit
expect:
  R1.owner empty
  R2.owner empty
  T1.n_held = 0
  T1.state = COMMITTED
  T1.end_time set
```

## Common Pitfalls

### Pitfall 1: Tăng `pc` trong `twopl.c`

Không làm vậy.

```text
pc là trách nhiệm của scheduler.
```

### Pitfall 2: Grant Lock Ngay Khi Unblock

Không nên grant ngay trong `unblock_next_waiter()`.

```text
Unblock chỉ chuyển WAITING -> ACTIVE.
Scheduler retry lock action sau.
```

### Pitfall 3: Push Duplicate Wait Queue

Nếu transaction retry nhiều lần, có thể bị push trùng.

```text
Luôn check wait_queue_contains trước khi push.
```

### Pitfall 4: Loop Sai Khi Unlock All

Nếu remove element khỏi `held[]` trong loop tăng dần, dễ skip phần tử.

Dùng:

```c
while (txn->n_held > 0) {
    int ri = txn->held[txn->n_held - 1];
    txn_unlock(s, txn_index, ri, time);
}
```

### Pitfall 5: Không Clear Wait State Khi Rollback

`txn_unlock_all()` cần clear:

```text
waiting_for
wait_start
remove from all wait queues
```

vì rollback có thể xảy ra khi victim đang WAITING.

## Checklist Trước Khi Báo Xong

- [ ] `txn_lock()` enforce 2PL.
- [ ] `txn_lock()` grant X-lock khi resource free.
- [ ] `txn_lock()` block khi resource owned by another txn.
- [ ] `txn_lock()` không add duplicate held lock.
- [ ] `txn_unlock()` release đúng owner.
- [ ] `txn_unlock()` set phase SHRINKING.
- [ ] `txn_unlock()` unblock next waiter nhưng không tăng pc.
- [ ] `txn_unlock_all()` release tất cả locks.
- [ ] `txn_unlock_all()` remove txn khỏi mọi wait queue.
- [ ] `txn_commit()` release all locks và set COMMITTED.
- [ ] Không gọi WFG/deadlock detection trong `twopl.c`.
- [ ] Không tính final metrics trong `twopl.c`.
