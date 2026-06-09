#include "deadlock.h"

static const char *action_name(ActionType action)
{
    switch (action) {
    case ACTION_LOCK:
        return "LOCK";
    case ACTION_UNLOCK:
        return "UNLOCK";
    case ACTION_COMMIT:
        return "COMMIT";
    default:
        return "UNKNOWN";
    }
}

static int any_waiting(Simulator *s)
{
    for (int i = 0; i < s->n_txns; i++) {
        if (s->txns[i].state == TXN_WAITING) {
            return 1;
        }
    }
    return 0;
}

static void compute_metrics(Simulator *s)
{
    double total_completion = 0.0;
    double total_wait = 0.0;
    int committed = 0;

    for (int i = 0; i < s->n_txns; i++) {
        Transaction *t = &s->txns[i];
        if (t->state == TXN_COMMITTED && t->end_time >= 0) {
            committed++;
            /* Use last_start_time so restarted transactions reflect
             * their final execution window, not the original start. */
            total_completion += t->end_time - t->last_start_time;
            total_wait += t->total_wait;
        }
    }

    s->metrics.committed = committed;
    s->metrics.avg_completion_time = committed ? total_completion / committed : 0.0;
    s->metrics.avg_wait_time = committed ? total_wait / committed : 0.0;
    s->metrics.throughput = s->n_txns ? (double)committed / s->n_txns : 0.0;
}

static void finish_active_transactions(Simulator *s)
{
    int finish_time = s->current_time + 1;

    for (;;) {
        int committed_this_round = 0;

        for (int i = 0; i < s->n_txns; i++) {
            if (s->txns[i].state == TXN_ACTIVE) {
                fprintf(s->log, "END auto-commit %s\n", s->txns[i].id);
                txn_commit(s, i, finish_time);
                committed_this_round++;
            }
        }

        /* Resolve any deadlock among remaining waiters; if resolved,
         * continue so the newly-unblocked transaction gets committed. */
        if (any_waiting(s)) {
            if (detect_and_resolve(s, finish_time)) {
                finish_time++;
                continue;
            }
        }

        if (committed_this_round == 0) {
            break;
        }
        finish_time++;
    }
}

void run_simulation(Simulator *s)
{
    fprintf(s->log, "Simulation start\n\n");

    for (int i = 0; i < s->n_events; i++) {
        Event *ev = &s->events[i];
        s->current_time = ev->time;

        int ti = find_txn(s, ev->txn_id);
        if (ti < 0) {
            ti = get_or_create_txn(s, ev->txn_id, ev->time);
        }

        fprintf(s->log, "EVENT %d t=%d %s %s %s\n",
            i, ev->time, ev->txn_id, action_name(ev->action), ev->resource_id);

        if (s->txns[ti].state == TXN_COMMITTED) {
            fprintf(s->log, "  SKIP committed transaction\n\n");
            continue;
        }
        if (s->txns[ti].state == TXN_WAITING && ev->action != ACTION_LOCK) {
            fprintf(s->log, "  SKIP waiting transaction\n\n");
            continue;
        }

        if (ev->action == ACTION_LOCK) {
            int ri = find_resource(s, ev->resource_id);
            if (ri < 0) {
                ri = get_or_create_resource(s, ev->resource_id);
            }
            if (!txn_lock(s, ti, ri, ev->time)) {
                detect_and_resolve(s, ev->time);
            }
        } else if (ev->action == ACTION_UNLOCK) {
            int ri = find_resource(s, ev->resource_id);
            if (ri >= 0) {
                txn_unlock(s, ti, ri, ev->time);
            }
        } else if (ev->action == ACTION_COMMIT) {
            txn_commit(s, ti, ev->time);
        }

        fprintf(s->log, "\n");
    }

    finish_active_transactions(s);
    compute_metrics(s);

    fprintf(s->log, "\nSimulation end\n");
}

void print_metrics(Simulator *s)
{
    compute_metrics(s);
    printf("Total transactions: %d\n", s->n_txns);
    printf("Committed: %d\n", s->metrics.committed);
    printf("Deadlocks detected: %d\n", s->metrics.deadlocks_detected);
    printf("Rollbacks: %d\n", s->metrics.rollbacks);
    printf("Average completion time: %.2f\n", s->metrics.avg_completion_time);
    printf("Average waiting time: %.2f\n", s->metrics.avg_wait_time);
    printf("Throughput: %.2f\n", s->metrics.throughput);
}

void save_metrics_csv(Simulator *s, const char *path)
{
    FILE *f;

    compute_metrics(s);
    f = fopen(path, "w");
    if (!f) {
        perror("fopen metrics");
        return;
    }

    fprintf(f, "metric,value\n");
    fprintf(f, "total_transactions,%d\n", s->n_txns);
    fprintf(f, "committed,%d\n", s->metrics.committed);
    fprintf(f, "deadlocks_detected,%d\n", s->metrics.deadlocks_detected);
    fprintf(f, "rollbacks,%d\n", s->metrics.rollbacks);
    fprintf(f, "avg_completion_time,%.2f\n", s->metrics.avg_completion_time);
    fprintf(f, "avg_waiting_time,%.2f\n", s->metrics.avg_wait_time);
    fprintf(f, "throughput,%.2f\n", s->metrics.throughput);
    fprintf(f, "\ntransaction,state,start_time,end_time,total_wait,rollbacks\n");

    for (int i = 0; i < s->n_txns; i++) {
        Transaction *t = &s->txns[i];
        fprintf(f, "%s,%s,%d,%d,%d,%d\n",
            t->id,
            txn_state_name(t->state),
            t->start_time,
            t->end_time,
            t->total_wait,
            t->rollback_count);
    }

    fclose(f);
}
