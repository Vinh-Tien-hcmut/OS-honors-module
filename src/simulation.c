#include "deadlock.h"

void run_simulation(Simulator *s)
{
    // TODO(Dev 4): implement discrete-time scheduler.
    // TODO(Dev 4): for each tick, iterate transactions.
    // TODO(Dev 4): skip COMMITTED, WAITING, ABORTED.
    // TODO(Dev 4): if TXN_RESTARTED and current_time >= ready_at, set ACTIVE.
    // TODO(Dev 4): if a txn was unblocked by lock release, retry current pc without pc++.
    // TODO(Dev 4): if current_time < ready_at, skip.
    // TODO(Dev 4): execute txn->actions[txn->pc].
    // TODO(Dev 4): lock success -> pc++.
    // TODO(Dev 4): lock blocked -> pc unchanged and call detect_and_resolve().
    // TODO(Dev 4): unlock success -> pc++.
    // TODO(Dev 4): pc >= n_actions -> implicit commit.
    // TODO(Dev 4): stop when all committed or MAX_TICKS reached.
}
