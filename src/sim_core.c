#include "deadlock.h"

#include <limits.h>

static char *csv_next(char **cursor)
{
    if (*cursor == NULL)
        return NULL;

    char *start = *cursor;
    char *comma = strchr(start, ',');

    if (comma != NULL) {
        *comma = '\0';
        *cursor = comma + 1;
    } else {
        /* Trường cuối cùng trên dòng */
        *cursor = NULL;
    }

    if (strlen(start) > 0) {
        char *end = start + strlen(start) - 1;
        while (end >= start && (*end == '\r' || *end == '\n' || *end == ' '))
            *end-- = '\0';
    }

    return start;
}

static int parse_priority(const char *s)
{
    if (s == NULL || s[0] == '\0')
        return DEADLOCK_PRIORITY_NORMAL;
    if (strcmp(s, "LOW") == 0)
        return DEADLOCK_PRIORITY_LOW;
    if (strcmp(s, "NORMAL") == 0)
        return DEADLOCK_PRIORITY_NORMAL;
    if (strcmp(s, "HIGH") == 0)
        return DEADLOCK_PRIORITY_HIGH;
    /* Thử parse số nguyên */
    return atoi(s);
}

static int parse_nonnegative_int(const char *s, int *out)
{
    char *end = NULL;
    long value;

    if (s == NULL || s[0] == '\0' || out == NULL)
        return -1;

    value = strtol(s, &end, 10);
    if (end == s || *end != '\0' || value < 0 || value > INT_MAX)
        return -1;

    *out = (int)value;
    return 0;
}

/* =========================================================
 * sim_init — Khởi tạo Simulator về trạng thái sạch.
 *
 *   - Toàn bộ vùng nhớ cần zero để tránh dữ liệu rác.
 *   - min_start_time = -1: chưa có transaction nào bắt đầu.
 *   - last_commit_time = -1: chưa có commit nào xảy ra.
 * ========================================================= */
void sim_init(Simulator *s)
{
    memset(s, 0, sizeof(Simulator));
    s->min_start_time   = -1;
    s->last_commit_time = -1;
}


int find_txn(const Simulator *s, const char *id)
{
    for (int i = 0; i < s->n_txns; i++) {
        if (strcmp(s->txns[i].id, id) == 0)
            return i;
    }
    return -1;
}


int find_resource(const Simulator *s, const char *id)
{
    for (int i = 0; i < s->n_resources; i++) {
        if (strcmp(s->resources[i].id, id) == 0)
            return i;
    }
    return -1;
}

/* =========================================================
 * get_or_create_txn — Lấy hoặc tạo mới transaction.
 * Trả về: index trong s->txns[], hoặc -1 nếu vượt MAX_TXN.
 *
 *
 *   Khi TẠO MỚI, khởi tạo đúng theo Two-Phase Locking:
 *     state = TXN_ACTIVE   : transaction sẵn sàng chạy hành động.
 *     phase = PHASE_GROWING: Growing Phase — cho phép acquire lock mới.
 *     pc = 0               : Program Counter, scheduler chạy actions[pc].
 *     ready_at = start_time: scheduler skip nếu current_time < ready_at.
 *     start_time           : KHÔNG thay đổi qua các lần restart;
 *                            completion_time = end_time - start_time
 *                            phản ánh toàn bộ chi phí kể cả rollback.
 *     last_start_time      : cập nhật mỗi khi restart, phục vụ debug.
 *     end_time = -1        : chưa commit.
 *     wait_start = -1      : chưa bị block.
 *     waiting_for = ""     : không đang chờ tài nguyên nào.
 *
 *   Khi TRANSACTION ĐÃ TỒN TẠI, cập nhật:
 *     - start_time: lấy min để đảm bảo đúng ngữ nghĩa ngay cả khi
 *       dataset không được sắp xếp theo time tăng dần.
 *     - deadlock_priority: nếu txn hiện đang ở NORMAL (chưa cấu hình)
 *       và dòng mới có priority rõ ràng hơn (LOW/HIGH), ghi nhận lại.
 * ========================================================= */
int get_or_create_txn(Simulator *s, const char *id, int start_time, int deadlock_priority)
{
    int idx = find_txn(s, id);
    if (idx >= 0) {
        Transaction *t = &s->txns[idx];

        // Cập nhật start_time nếu start_time mới nhỏ hơn.
        if (start_time < t->start_time) {
            t->start_time      = start_time;
            t->last_start_time = start_time;
            t->ready_at        = start_time;
            if (start_time < s->min_start_time)
                s->min_start_time = start_time;
        }

        // Cập nhật deadlock_priority nếu txn hiện đang NORMAL và dòng mới có priority khác NORMAL (LOW hoặc HIGH).
        if (deadlock_priority != DEADLOCK_PRIORITY_NORMAL &&
            t->deadlock_priority == DEADLOCK_PRIORITY_NORMAL) {
            t->deadlock_priority = deadlock_priority;
        }

        return idx;
    }

    if (s->n_txns >= MAX_TXN) {
        fprintf(stderr, "[sim_core] Error: MAX_TXN limit (%d) exceeded.\n", MAX_TXN);
        return -1;
    }

    /* Tạo mới */
    idx = s->n_txns++;
    Transaction *t = &s->txns[idx];

    /* Gán định danh */
    strncpy(t->id, id, MAX_NAME - 1);
    t->id[MAX_NAME - 1] = '\0';

    /* Trạng thái ban đầu theo đúng 2PL */
    t->state     = TXN_ACTIVE;
    t->phase     = PHASE_GROWING;
    t->pc        = 0;
    t->n_actions = 0;

    /* Thời gian */
    t->start_time      = start_time;
    t->last_start_time = start_time;
    t->ready_at        = start_time;
    t->end_time        = -1;
    t->wait_start      = -1;
    t->total_wait      = 0;

    /* Victim selection */
    t->deadlock_priority = deadlock_priority;

    /* Đếm */
    t->rollback_count    = 0;
    t->restart_count     = 0;
    t->last_rollback_cost = 0;

    /* Khóa đang giữ */
    t->n_held = 0;
    memset(t->held, 0, sizeof(t->held));

    /* Chờ tài nguyên */
    t->waiting_for[0] = '\0';

    /* Cập nhật min_start_time của Simulator (dùng cho throughput) */
    if (s->min_start_time == -1 || start_time < s->min_start_time)
        s->min_start_time = start_time;

    return idx;
}

/* =========================================================
 * get_or_create_resource — Lấy hoặc tạo mới resource.
 * Trả về: index trong s->resources[], hoặc -1 nếu vượt MAX_RESOURCE.
 *
 *   owner = ""        : chưa có transaction nào giữ X-lock.
 *   wait_queue rỗng   : FIFO queue, Lock Manager (Dev 2) push/pop
 *                       khi block/unblock transaction.
 *   wq_head = wq_tail : circular queue rỗng khi head == tail.
 * ========================================================= */
int get_or_create_resource(Simulator *s, const char *id)
{
    int idx = find_resource(s, id);
    if (idx >= 0)
        return idx;

    if (s->n_resources >= MAX_RESOURCE) {
        fprintf(stderr, "[sim_core] Error: MAX_RESOURCE limit (%d) exceeded.\n", MAX_RESOURCE);
        return -1;
    }

    /* Tạo mới */
    idx = s->n_resources++;
    Resource *r = &s->resources[idx];

    strncpy(r->id, id, MAX_NAME - 1);
    r->id[MAX_NAME - 1] = '\0';

    r->owner[0] = '\0'; /* Chưa có chủ X-lock */
    r->wq_head  = 0;    /* FIFO wait_queue rỗng */
    r->wq_tail  = 0;

    return idx;
}

/* =========================================================
 * append_action — Thêm một hành động vào script của transaction.
 * Trả về: 0 nếu thành công, -1 nếu vượt MAX_EVENTS.
 * ========================================================= */
int append_action(Transaction *txn, const Event *event)
{
    if (txn->n_actions >= MAX_EVENTS) {
        fprintf(stderr, "[sim_core] Error: transaction %s exceeded MAX_EVENTS (%d).\n",
                txn->id, MAX_EVENTS);
        return -1;
    }
    txn->actions[txn->n_actions++] = *event;
    return 0;
}

/* =========================================================
 * load_transactions — Đọc CSV và nạp vào Simulator.
 * Trả về: 0 nếu thành công, -1 nếu lỗi.
 *
 * Xử lý:
 *   - Bỏ qua dòng header (bắt đầu bằng "time").
 *   - Validate action: chỉ chấp nhận lock/unlock/commit.
 *   - Validate lock_type: chỉ chấp nhận X (với action lock/unlock).
 *   - deadlock_priority: tùy chọn, mặc định NORMAL=0.
 *   - action=commit: resource_id thường là "-", KHÔNG tạo resource.
 *   - Gom nhiều dòng cùng txn_id vào Transaction.actions[].
 *   - Mọi lỗi dữ liệu đều dừng load (break) và trả về -1.
 * ========================================================= */
int load_transactions(Simulator *s, const char *csv_path)
{
    FILE *fp = fopen(csv_path, "r");
    if (fp == NULL) {
        fprintf(stderr, "[sim_core] Error: cannot open file '%s'.\n", csv_path);
        return -1;
    }

    char line[512];
    int  line_num = 0;
    int  result   = 0;

    while (fgets(line, sizeof(line), fp) != NULL) {
        line_num++;

        /* Loại bỏ newline/carriage return cuối dòng */
        char *end = line + strlen(line) - 1;
        while (end >= line && (*end == '\r' || *end == '\n'))
            *end-- = '\0';

        /* Bỏ qua dòng trống */
        if (line[0] == '\0')
            continue;

        /* Bỏ qua dòng header (bắt đầu bằng "time") */
        if (strncmp(line, "time", 4) == 0)
            continue;

        /* ---- Tách các trường bằng csv_next ---- */
        char *cursor = line;

        char *f_time = csv_next(&cursor); 
        char *f_txn  = csv_next(&cursor); 
        char *f_act  = csv_next(&cursor); 
        char *f_res  = csv_next(&cursor); 
        char *f_lock = csv_next(&cursor); 
        char *f_prio = csv_next(&cursor); 


        if (!f_time || !f_txn || !f_act || !f_res || !f_lock) {
            fprintf(stderr, "[sim_core] Line %d: missing mandatory field"
                    " (need: time,txn_id,action,resource_id,lock_type).\n", line_num);
            result = -1;
            break;
        }

        /* Parse time */
        int time_val;
        if (parse_nonnegative_int(f_time, &time_val) < 0) {
            fprintf(stderr, "[sim_core] Line %d: invalid time '%s'"
                    " (expected non-negative integer).\n", line_num, f_time);
            result = -1;
            break;
        }

        /* Validate và parse action */
        ActionType action_type;
        if (strcmp(f_act, "lock") == 0) {
            action_type = ACTION_LOCK;
        } else if (strcmp(f_act, "unlock") == 0) {
            action_type = ACTION_UNLOCK;
        } else if (strcmp(f_act, "commit") == 0) {
            action_type = ACTION_COMMIT;
        } else {
            fprintf(stderr, "[sim_core] Line %d: invalid action '%s'"
                    " (accepted: lock, unlock, commit).\n", line_num, f_act);
            result = -1;
            break;
        }
   
        
        LockType lock_type = LOCK_X; 
        if (action_type == ACTION_LOCK || action_type == ACTION_UNLOCK) {
            if (strcmp(f_lock, "X") != 0) {
                fprintf(stderr, "[sim_core] Line %d: invalid lock_type '%s'"
                        " (only X is supported).\n", line_num, f_lock);
                result = -1;
                break;
            }
        }

        /* Parse deadlock_priority*/
        int priority = parse_priority(f_prio);

        /* ---- Nạp vào Simulator ---- */

        /* Lấy/tạo transaction */
        int txn_idx = get_or_create_txn(s, f_txn, time_val, priority);
        if (txn_idx < 0) {
            result = -1;
            break;
        }
        Transaction *txn = &s->txns[txn_idx];

        /* Lấy/tạo resource — chỉ với lock/unlock.
         * action=commit: resource_id thường là "-", KHÔNG tạo resource. */
        if (action_type == ACTION_LOCK || action_type == ACTION_UNLOCK) {
            int res_idx = get_or_create_resource(s, f_res);
            if (res_idx < 0) {
                result = -1;
                break;
            }
        }

        /* Tạo Event và gắn vào transaction script */
        Event ev;
        memset(&ev, 0, sizeof(ev));
        ev.time              = time_val;
        ev.action            = action_type;
        ev.lock_type         = lock_type;
        ev.deadlock_priority = priority;
        strncpy(ev.txn_id, f_txn, MAX_NAME - 1);
        ev.txn_id[MAX_NAME - 1] = '\0';
        strncpy(ev.resource_id, f_res, MAX_NAME - 1);
        ev.resource_id[MAX_NAME - 1] = '\0';

        if (append_action(txn, &ev) < 0) {
            result = -1;
            break;
        }
    }

    fclose(fp);
    return result;
}
