#include "deadlock.h"

LockResult txn_lock(Simulator *s, int txn_index, int resource_index, int time)
{
    // TODO(Dev 2): if txn.phase == PHASE_SHRINKING, return LOCK_RESULT_2PL_VIOLATION.
    // TODO(Dev 2): if resource has no owner, grant X-lock.
    // TODO(Dev 2): if resource owner is same txn, return LOCK_RESULT_GRANTED.
    // TODO(Dev 2): if resource owned by another txn, block current txn.
    // TODO(Dev 2): on block, set state=WAITING, waiting_for, wait_start, push wait_queue.
}

void txn_unlock(Simulator *s, int txn_index, int resource_index, int time)
{
    // TODO(Dev 2): release lock only if txn owns resource.
    // TODO(Dev 2): clear resource owner and remove resource from txn->held[].
    // TODO(Dev 2): set txn.phase = PHASE_SHRINKING.
    // TODO(Dev 2): wake/unblock next waiter, but do not increment its pc.
    // TODO(Dev 2): unblocked txn retries the same lock action in scheduler.
}

void txn_unlock_all(Simulator *s, int txn_index, int time)
{
    // TODO(Dev 2): release every resource in txn->held[].
    // TODO(Dev 2): remove txn from all wait queues.
    // TODO(Dev 2): clear waiting_for and wait_start.
}

void txn_commit(Simulator *s, int txn_index, int time)
{
    // TODO(Dev 2): call txn_unlock_all().
    // TODO(Dev 2): set state=TXN_COMMITTED and end_time=time.
    // TODO(Dev 2): update simulator last_commit_time.
}
