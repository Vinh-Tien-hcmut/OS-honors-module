#include "deadlock.h"

void wfg_rebuild(Simulator *s)
{
    memset(&s->wfg, 0, sizeof(s->wfg));
    s->wfg.n = s->n_txns;

    for (int i = 0; i < s->n_txns; i++) {
        Transaction *t = &s->txns[i];
        if (t->state != TXN_WAITING || t->waiting_for[0] == '\0') {
            continue;
        }

        int ri = find_resource(s, t->waiting_for);
        if (ri < 0 || s->resources[ri].owner[0] == '\0') {
            continue;
        }

        int owner = find_txn(s, s->resources[ri].owner);
        if (owner >= 0 && owner != i) {
            s->wfg.adj[i][owner] = 1;
        }
    }
}

static int dfs(WaitForGraph *g, int u, int *cycle, int *cycle_len,
               int *visited, int *in_stack, int *parent)
{
    visited[u] = 1;
    in_stack[u] = 1;

    for (int v = 0; v < g->n; v++) {
        if (!g->adj[u][v]) {
            continue;
        }
        if (!visited[v]) {
            parent[v] = u;
            if (dfs(g, v, cycle, cycle_len, visited, in_stack, parent)) {
                return 1;
            }
        } else if (in_stack[v]) {
            int cur = u;
            *cycle_len = 0;
            cycle[(*cycle_len)++] = v;
            while (cur != v && cur >= 0 && *cycle_len < MAX_TXN) {
                cycle[(*cycle_len)++] = cur;
                cur = parent[cur];
            }
            for (int a = 0, b = *cycle_len - 1; a < b; a++, b--) {
                int tmp = cycle[a];
                cycle[a] = cycle[b];
                cycle[b] = tmp;
            }
            return 1;
        }
    }

    in_stack[u] = 0;
    return 0;
}

int wfg_has_cycle(Simulator *s, int *cycle, int *cycle_len)
{
    int visited[MAX_TXN];
    int in_stack[MAX_TXN];
    int parent[MAX_TXN];

    memset(visited,  0, sizeof(visited));
    memset(in_stack, 0, sizeof(in_stack));
    for (int i = 0; i < MAX_TXN; i++)
        parent[i] = -1;

    *cycle_len = 0;
    for (int i = 0; i < s->wfg.n; i++) {
        if (!visited[i] &&
            dfs(&s->wfg, i, cycle, cycle_len, visited, in_stack, parent)) {
            return 1;
        }
    }
    return 0;
}

int detect_and_resolve(Simulator *s, int time)
{
    int cycle[MAX_TXN];
    int cycle_len = 0;

    wfg_rebuild(s);
    fprintf(s->log, "  WFG at t=%d\n", time);

    int edge_count = 0;
    for (int i = 0; i < s->n_txns; i++) {
        for (int j = 0; j < s->n_txns; j++) {
            if (s->wfg.adj[i][j]) {
                fprintf(s->log, "    %s -> %s\n", s->txns[i].id, s->txns[j].id);
                edge_count++;
            }
        }
    }
    if (edge_count == 0) {
        fprintf(s->log, "    no edges\n");
    }

    if (!wfg_has_cycle(s, cycle, &cycle_len)) {
        fprintf(s->log, "  DETECT no cycle\n");
        return 0;
    }

    s->metrics.deadlocks_detected++;
    fprintf(s->log, "  DEADLOCK cycle:");
    for (int i = 0; i < cycle_len; i++) {
        fprintf(s->log, " %s", s->txns[cycle[i]].id);
    }
    fprintf(s->log, " %s\n", s->txns[cycle[0]].id);

    int victim = cycle[0];
    for (int i = 1; i < cycle_len; i++) {
        int ti = cycle[i];
        if (s->txns[ti].last_start_time > s->txns[victim].last_start_time) {
            victim = ti;
        }
    }

    Transaction *t = &s->txns[victim];
    if (t->state == TXN_WAITING && t->wait_start >= 0) {
        t->total_wait += time - t->wait_start;
    }

    fprintf(s->log, "  VICTIM %s rollback\n", t->id);
    txn_unlock_all(s, victim, time);
    t->state = TXN_ACTIVE;
    t->last_start_time = time;
    t->end_time = -1;
    t->wait_start = -1;
    t->waiting_for[0] = '\0';
    t->rollback_count++;
    s->metrics.rollbacks++;

    fprintf(s->log, "  RESTART %s at t=%d\n", t->id, time);
    return 1;
}
