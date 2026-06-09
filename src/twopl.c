#include "deadlock.h"

static int wq_empty(Resource *r)
{
    return r->wq_head == r->wq_tail;
}

static int wq_contains(Resource *r, const char *txn_id)
{
    for (int i = r->wq_head; i != r->wq_tail; i = (i + 1) % MAX_TXN) {
        if (strcmp(r->wait_queue[i], txn_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static void wq_push(Resource *r, const char *txn_id)
{
    if (wq_contains(r, txn_id)) {
        return;
    }
    copy_name(r->wait_queue[r->wq_tail], txn_id);
    r->wq_tail = (r->wq_tail + 1) % MAX_TXN;
}

static int wq_pop(Resource *r, char *txn_id)
{
    if (wq_empty(r)) {
        return 0;
    }
    copy_name(txn_id, r->wait_queue[r->wq_head]);
    r->wq_head = (r->wq_head + 1) % MAX_TXN;
    return 1;
}

static void wq_remove(Resource *r, const char *txn_id)
{
    char tmp[MAX_TXN][MAX_NAME];
    int count = 0;

    for (int i = r->wq_head; i != r->wq_tail; i = (i + 1) % MAX_TXN) {
        if (strcmp(r->wait_queue[i], txn_id) != 0) {
            copy_name(tmp[count++], r->wait_queue[i]);
        }
    }

    r->wq_head = 0;
    r->wq_tail = 0;
    for (int i = 0; i < count; i++) {
        copy_name(r->wait_queue[r->wq_tail], tmp[i]);
        r->wq_tail = (r->wq_tail + 1) % MAX_TXN;
    }
}

static int txn_holds(Transaction *t, int ri)
{
    for (int i = 0; i < t->n_held; i++) {
        if (t->held[i] == ri) {
            return 1;
        }
    }
    return 0;
}

static void txn_add_lock(Transaction *t, int ri)
{
    if (!txn_holds(t, ri) && t->n_held < MAX_RESOURCE) {
        t->held[t->n_held++] = ri;
    }
}

static void txn_remove_lock(Transaction *t, int ri)
{
    for (int i = 0; i < t->n_held; i++) {
        if (t->held[i] == ri) {
            t->held[i] = t->held[t->n_held - 1];
            t->n_held--;
            return;
        }
    }
}

static void remove_from_all_wait_queues(Simulator *s, const char *txn_id)
{
    for (int i = 0; i < s->n_resources; i++) {
        wq_remove(&s->resources[i], txn_id);
    }
}

static void wake_next_waiter(Simulator *s, int ri, int time)
{
    Resource *r = &s->resources[ri];
    char next_id[MAX_NAME];

    while (wq_pop(r, next_id)) {
        int ti = find_txn(s, next_id);
        if (ti < 0) {
            continue;
        }

        Transaction *t = &s->txns[ti];
        if (t->state != TXN_WAITING || strcmp(t->waiting_for, r->id) != 0) {
            continue;
        }

        copy_name(r->owner, t->id);
        txn_add_lock(t, ri);
        t->state = TXN_ACTIVE;
        t->waiting_for[0] = '\0';
        if (t->wait_start >= 0) {
            t->total_wait += time - t->wait_start;
        }
        t->wait_start = -1;
        fprintf(s->log, "  t=%d WAKE %s now owns %s\n", time, t->id, r->id);
        return;
    }
}

int txn_lock(Simulator *s, int ti, int ri, int time)
{
    Transaction *t = &s->txns[ti];
    Resource *r = &s->resources[ri];

    if (txn_holds(t, ri)) {
        fprintf(s->log, "  t=%d HOLD %s already owns %s\n", time, t->id, r->id);
        return 1;
    }

    if (r->owner[0] == '\0') {
        copy_name(r->owner, t->id);
        txn_add_lock(t, ri);
        t->state = TXN_ACTIVE;
        t->waiting_for[0] = '\0';
        t->wait_start = -1;
        fprintf(s->log, "  t=%d GRANT %s -> %s\n", time, t->id, r->id);
        return 1;
    }

    if (strcmp(r->owner, t->id) == 0) {
        txn_add_lock(t, ri);
        return 1;
    }

    wq_push(r, t->id);
    if (t->state != TXN_WAITING) {
        t->state = TXN_WAITING;
        t->wait_start = time;
        copy_name(t->waiting_for, r->id);
    }
    fprintf(s->log, "  t=%d BLOCK %s waits for %s owned by %s\n",
        time, t->id, r->id, r->owner);
    return 0;
}

void txn_unlock(Simulator *s, int ti, int ri, int time)
{
    Transaction *t = &s->txns[ti];
    Resource *r = &s->resources[ri];

    if (strcmp(r->owner, t->id) != 0) {
        return;
    }

    r->owner[0] = '\0';
    txn_remove_lock(t, ri);
    fprintf(s->log, "  t=%d RELEASE %s -> %s\n", time, t->id, r->id);
    wake_next_waiter(s, ri, time);
}

void txn_unlock_all(Simulator *s, int ti, int time)
{
    Transaction *t = &s->txns[ti];

    while (t->n_held > 0) {
        int ri = t->held[t->n_held - 1];
        txn_unlock(s, ti, ri, time);
    }

    remove_from_all_wait_queues(s, t->id);
    t->waiting_for[0] = '\0';
    t->wait_start = -1;
}

void txn_commit(Simulator *s, int ti, int time)
{
    Transaction *t = &s->txns[ti];

    if (t->state == TXN_COMMITTED) {
        return;
    }
    if (t->state == TXN_WAITING) {
        fprintf(s->log, "  t=%d SKIP commit for waiting transaction %s\n", time, t->id);
        return;
    }

    txn_unlock_all(s, ti, time);
    t->state = TXN_COMMITTED;
    t->end_time = time;
    fprintf(s->log, "  t=%d COMMIT %s\n", time, t->id);
}
