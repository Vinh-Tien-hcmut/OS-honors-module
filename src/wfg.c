#include "deadlock.h"

void wfg_rebuild(Simulator *s)
{
    // TODO(Dev 3): clear wait-for graph.
    // TODO(Dev 3): for each WAITING txn, find resource in waiting_for.
    // TODO(Dev 3): if resource has owner, add edge waiting_txn -> owner_txn.
    // TODO(Dev 3): log WAIT_FOR_EDGE for demo/report.
}

int wfg_has_cycle(const Simulator *s, int *cycle, int *cycle_len)
{
    // TODO(Dev 3): implement DFS cycle detection.
    // TODO(Dev 3): fill cycle[] with transaction indexes in the cycle.
    // TODO(Dev 3): set cycle_len and return 1 if cycle exists, else return 0.
}

int select_victim(const Simulator *s, const int *cycle, int cycle_len)
{
    // TODO(Dev 3): choose victim by policy:
    // 1. lowest deadlock_priority
    // 2. fewest held locks (n_held)
    // 3. larger txn_id for deterministic tie-break
}

int detect_and_resolve(Simulator *s, int time)
{
    // TODO(Dev 3): increment deadlock_checks.
    // TODO(Dev 3): rebuild WFG and detect cycle.
    // TODO(Dev 3): if no cycle, return 0.
    // TODO(Dev 3): choose victim and increment deadlocks_detected.
    // TODO(Dev 3): call metrics_record_rollback() before releasing locks.
    // TODO(Dev 3): release victim locks.
    // TODO(Dev 3): reset victim pc=0, phase=GROWING, state=TXN_RESTARTED.
    // TODO(Dev 3): set victim ready_at = time + 1 and increment restart_count.
}
