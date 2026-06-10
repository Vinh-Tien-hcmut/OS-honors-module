#include "deadlock.h"

void metrics_record_rollback(Simulator *s, Transaction *victim)
{
    // TODO(Dev 4): call before releasing victim locks.
    // TODO(Dev 4): rollback_cost = victim->n_held.
    // TODO(Dev 4): victim->last_rollback_cost = rollback_cost.
    // TODO(Dev 4): s->metrics.total_rollback_cost += rollback_cost.
    // TODO(Dev 4): s->metrics.rollbacks++.
}

void metrics_finalize(Simulator *s)
{
    // TODO(Dev 4): count committed transactions.
    // TODO(Dev 4): completion_time = end_time - start_time.
    // TODO(Dev 4): avg_latency = avg_completion_time.
    // TODO(Dev 4): throughput = completed / (last_commit_time - min_start_time + 1).
    // TODO(Dev 4): average_rollback_cost = total_rollback_cost / rollbacks if rollbacks > 0.
}

void print_metrics(const Simulator *s)
{
    // TODO(Dev 4): print required metrics to stdout.
    // Required: rollbacks, completed_transactions, average_completion_time, throughput.
    // Extra for report: average_latency, total_rollback_cost, average_rollback_cost.
}

void save_metrics_csv(const Simulator *s, const char *path)
{
    // TODO(Dev 4): write metrics as CSV for report charts.
}
