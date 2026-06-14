#include "deadlock.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static FILE *g_log = NULL;
void simulation_set_log(FILE *f) { g_log = f; }
#define LOG(...) do { if (g_log) fprintf(g_log, __VA_ARGS__); } while(0)

void sim_log_event(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);

    if (g_log != NULL) {
        va_start(args, fmt);
        vfprintf(g_log, fmt, args);
        va_end(args);
    }
}

/* ── run_simulation ───────────────────────────────────────────────── *
 * Discrete-time scheduler (design.md: Scheduler section).
 *
 * Each tick:
 *   for each transaction:
 *     COMMITTED/WAITING/ABORTED -> skip
 *     RESTARTED && tick >= ready_at -> ACTIVE
 *     RESTARTED && tick <  ready_at -> skip
 *     ACTIVE -> execute actions[pc]
 *       lock granted  -> pc++
 *       lock blocked  -> pc unchanged, call detect_and_resolve()
 *       2PL violation -> pc++  (skip invalid action)
 *       unlock        -> pc++
 *       commit action -> commit, done
 *     pc >= n_actions -> implicit commit
 * ─────────────────────────────────────────────────────────────── */
void run_simulation(Simulator *s)
{
    LOG("=== Simulation start ===\n\n");

    for (int tick = 0; tick < MAX_TICKS; tick++) {
        s->current_time = tick;

        /* Check termination: all transactions committed */
        int active = 0;
        for (int i = 0; i < s->n_txns; i++) {
            TxnState st = s->txns[i].state;
            if (st != TXN_COMMITTED)
                active++;
        }
        if (active == 0) break;

        for (int i = 0; i < s->n_txns; i++) {
            Transaction *t = &s->txns[i];

            /* Skip terminal / blocked states */
            if (t->state == TXN_COMMITTED) continue;
            if (t->state == TXN_WAITING)   continue;
            if (t->state == TXN_ABORTED)   continue;

            /* RESTARTED: wait until ready_at */
            if (t->state == TXN_RESTARTED) {
                if (tick >= t->ready_at)
                    t->state = TXN_ACTIVE;
                else
                    continue;
            }

            if (tick < t->ready_at) continue;

            /* Implicit commit when pc has consumed all actions */
            if (t->pc >= t->n_actions) {
                txn_commit(s, i, tick);
                continue;
            }

            /* Execute action at pc */
            Event *ev = &t->actions[t->pc];

            if (tick < ev->time && t->restart_count == 0) continue;

            LOG("t=%d %s pc=%d %s %s\n",
                tick, t->id, t->pc,
                ev->action == ACTION_LOCK   ? "LOCK"   :
                ev->action == ACTION_UNLOCK ? "UNLOCK" : "COMMIT",
                ev->resource_id);

            if (ev->action == ACTION_LOCK) {
                int ri = find_resource(s, ev->resource_id);
                if (ri < 0) { t->pc++; continue; }

                LockResult r = txn_lock(s, i, ri, tick);
                if (r == LOCK_RESULT_GRANTED) {
                    t->pc++;
                } else if (r == LOCK_RESULT_BLOCKED) {
                    /* pc stays — detect deadlock eagerly */
                    detect_and_resolve(s, tick);
                } else {
                    /* 2PL_VIOLATION: skip this action */
                    t->pc++;
                }

            } else if (ev->action == ACTION_UNLOCK) {
                int ri = find_resource(s, ev->resource_id);
                if (ri >= 0) txn_unlock(s, i, ri, tick);
                t->pc++;

            } else { /* ACTION_COMMIT */
                txn_commit(s, i, tick);
                /* pc++ not needed: txn is COMMITTED, loop will skip it */
            }
        }
    }

    LOG("\n=== Simulation end (tick=%d) ===\n", s->current_time);
    metrics_finalize(s);
}
