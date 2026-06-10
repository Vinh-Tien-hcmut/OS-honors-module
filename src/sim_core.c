#include "deadlock.h"

void sim_init(Simulator *s)
{
    // TODO(Dev 1): zero Simulator fields.
    // TODO(Dev 1): set min_start_time = -1 and last_commit_time = -1.
    // TODO(Dev 1): initialize arrays/state needed by parser and scheduler.
}

int load_transactions(Simulator *s, const char *csv_path)
{
    // TODO(Dev 1): read CSV with columns:
    // time,txn_id,action,resource_id,lock_type[,deadlock_priority]
    // TODO(Dev 1): validate lock_type = X only.
    // TODO(Dev 1): parse action = lock/unlock/commit.
    // TODO(Dev 1): parse optional deadlock_priority, default NORMAL = 0.
    // TODO(Dev 1): group rows by txn_id into Transaction.actions[].
    // TODO(Dev 1): create Resource entries for lock/unlock actions.
}

int append_action(Transaction *txn, const Event *event)
{
    // TODO(Dev 1): append event to txn->actions[] and increment txn->n_actions.
    // TODO(Dev 1): guard MAX_EVENTS.
}

int find_txn(const Simulator *s, const char *id)
{
    // TODO(Dev 1): return transaction index by id, or -1.
}

int find_resource(const Simulator *s, const char *id)
{
    // TODO(Dev 1): return resource index by id, or -1.
}

int get_or_create_txn(Simulator *s, const char *id, int start_time, int deadlock_priority)
{
    // TODO(Dev 1): find existing transaction or create a new one.
    // TODO(Dev 1): initialize state=ACTIVE, phase=GROWING, pc=0, ready_at=start_time.
    // TODO(Dev 1): initialize start_time, last_start_time, end_time, wait_start.
    // TODO(Dev 1): initialize deadlock_priority.
}

int get_or_create_resource(Simulator *s, const char *id)
{
    // TODO(Dev 1): find existing resource or create a new one.
    // TODO(Dev 1): initialize owner empty and wait_queue empty.
}
