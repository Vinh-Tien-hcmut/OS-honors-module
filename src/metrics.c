#include "deadlock.h"
#include <stdio.h>
#include <string.h>

/* ── metrics_record_rollback ──────────────────────────────────────── *
 * Must be called BEFORE releasing victim's locks so n_held is correct.
 * ─────────────────────────────────────────────────────────────── */
void metrics_record_rollback(Simulator *s, Transaction *victim)
{
    int cost = victim->n_held;
    victim->last_rollback_cost         = cost;
    s->metrics.total_rollback_cost    += cost;
    s->metrics.rollbacks++;
}

/* ── metrics_finalize ─────────────────────────────────────────────── *
 * completion_time = end_time - start_time  (uses original start_time
 *                   to capture full cost of restarts per design.md)
 * throughput      = committed / (last_commit_time - min_start_time + 1)
 * ─────────────────────────────────────────────────────────────── */
void metrics_finalize(Simulator *s)
{
    int    n    = 0;
    double sum_comp = 0.0, sum_wait = 0.0;

    for (int i = 0; i < s->n_txns; i++) {
        Transaction *t = &s->txns[i];
        if (t->state == TXN_COMMITTED && t->end_time >= 0) {
            n++;
            sum_comp += t->end_time - t->start_time;
            sum_wait += t->total_wait;
        }
    }

    s->metrics.committed         = n;
    s->metrics.avg_completion_time = n ? sum_comp / n : 0.0;
    s->metrics.avg_latency         = s->metrics.avg_completion_time;
    s->metrics.avg_wait_time       = n ? sum_wait / n : 0.0;

    int window = (s->last_commit_time >= 0 && s->min_start_time >= 0)
                 ? s->last_commit_time - s->min_start_time + 1
                 : 1;
    s->metrics.throughput = window > 0 ? (double)n / window : 0.0;

    s->metrics.avg_rollback_cost =
        s->metrics.rollbacks > 0
        ? (double)s->metrics.total_rollback_cost / s->metrics.rollbacks
        : 0.0;
}

/* ── print_metrics ────────────────────────────────────────────────── */

void print_metrics(const Simulator *s)
{
    const Metrics *m = &s->metrics;
    printf("rollbacks:              %d\n",   m->rollbacks);
    printf("completed_transactions: %d\n",   m->committed);
    printf("avg_completion_time:    %.2f\n", m->avg_completion_time);
    printf("throughput:             %.4f\n", m->throughput);
    printf("avg_latency:            %.2f\n", m->avg_latency);
    printf("avg_wait_time:          %.2f\n", m->avg_wait_time);
    printf("deadlocks_detected:     %d\n",   m->deadlocks_detected);
    printf("deadlock_checks:        %d\n",   m->deadlock_checks);
    printf("total_rollback_cost:    %d\n",   m->total_rollback_cost);
    printf("avg_rollback_cost:      %.2f\n", m->avg_rollback_cost);
}

/* ── save_metrics_csv ─────────────────────────────────────────────── */

void save_metrics_csv(const Simulator *s, const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) { perror("save_metrics_csv"); return; }

    const Metrics *m = &s->metrics;
    fprintf(f, "metric,value\n");
    fprintf(f, "rollbacks,%d\n",              m->rollbacks);
    fprintf(f, "completed_transactions,%d\n", m->committed);
    fprintf(f, "avg_completion_time,%.2f\n",  m->avg_completion_time);
    fprintf(f, "throughput,%.4f\n",           m->throughput);
    fprintf(f, "avg_latency,%.2f\n",          m->avg_latency);
    fprintf(f, "avg_wait_time,%.2f\n",        m->avg_wait_time);
    fprintf(f, "deadlocks_detected,%d\n",     m->deadlocks_detected);
    fprintf(f, "deadlock_checks,%d\n",        m->deadlock_checks);
    fprintf(f, "total_rollback_cost,%d\n",    m->total_rollback_cost);
    fprintf(f, "avg_rollback_cost,%.2f\n",    m->avg_rollback_cost);

    fprintf(f, "\ntxn_id,state,start,end,completion,total_wait,"
               "rollbacks,restarts,last_rollback_cost\n");
    for (int i = 0; i < s->n_txns; i++) {
        const Transaction *t = &s->txns[i];
        const char *st =
            t->state == TXN_COMMITTED ? "COMMITTED" :
            t->state == TXN_RESTARTED ? "RESTARTED" :
            t->state == TXN_WAITING   ? "WAITING"   :
            t->state == TXN_ABORTED   ? "ABORTED"   : "ACTIVE";
        int comp = (t->end_time >= 0) ? t->end_time - t->start_time : -1;
        fprintf(f, "%s,%s,%d,%d,%d,%d,%d,%d,%d\n",
                t->id, st,
                t->start_time, t->end_time, comp,
                t->total_wait, t->rollback_count,
                t->restart_count, t->last_rollback_cost);
    }
    fclose(f);
}