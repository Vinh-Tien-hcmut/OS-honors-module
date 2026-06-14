#include "deadlock.h"

#include <stdio.h>
#include <string.h>

static void copy_name_local(char *dst, const char *src)
{
    strncpy(dst, src, MAX_NAME - 1);
    dst[MAX_NAME - 1] = '\0';
}

static int valid_txn_index(const Simulator *s, int txn_index)
{
    return s != NULL && txn_index >= 0 && txn_index < s->n_txns;
}

static int valid_resource_index(const Simulator *s, int resource_index)
{
    return s != NULL && resource_index >= 0 && resource_index < s->n_resources;
}

static int txn_holds_resource(const Transaction *txn, int resource_index)
{
    for (int i = 0; i < txn->n_held; i++) {
        if (txn->held[i] == resource_index) {
            return 1;
        }
    }
    return 0;
}

static int txn_add_lock(Transaction *txn, int resource_index)
{
    if (txn_holds_resource(txn, resource_index)) {
        return 1;
    }
    if (txn->n_held >= MAX_RESOURCE) {
        return 0;
    }

    txn->held[txn->n_held] = resource_index;
    txn->n_held++;
    return 1;
}

static void txn_remove_lock(Transaction *txn, int resource_index)
{
    for (int i = 0; i < txn->n_held; i++) {
        if (txn->held[i] == resource_index) {
            txn->held[i] = txn->held[txn->n_held - 1];
            txn->n_held--;
            return;
        }
    }
}

static int wait_queue_contains(const Resource *resource, const char *txn_id)
{
    for (int i = resource->wq_head; i < resource->wq_tail; i++) {
        if (strcmp(resource->wait_queue[i], txn_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int wait_queue_push(Resource *resource, const char *txn_id)
{
    if (wait_queue_contains(resource, txn_id)) {
        return 1;
    }
    if (resource->wq_tail >= MAX_TXN) {
        return 0;
    }

    copy_name_local(resource->wait_queue[resource->wq_tail], txn_id);
    resource->wq_tail++;
    return 1;
}

static int wait_queue_pop(Resource *resource, char *txn_id)
{
    if (resource->wq_head >= resource->wq_tail) {
        return 0;
    }

    copy_name_local(txn_id, resource->wait_queue[resource->wq_head]);
    resource->wq_head++;

    if (resource->wq_head == resource->wq_tail) {
        resource->wq_head = 0;
        resource->wq_tail = 0;
    }

    return 1;
}

static int wait_queue_peek(const Resource *resource, char *txn_id)
{
    if (resource->wq_head >= resource->wq_tail) {
        return 0;
    }

    copy_name_local(txn_id, resource->wait_queue[resource->wq_head]);
    return 1;
}

static int wait_queue_pop_if_front(Resource *resource, const char *txn_id)
{
    char front[MAX_NAME];

    if (!wait_queue_peek(resource, front)) {
        return 0;
    }
    if (strcmp(front, txn_id) != 0) {
        return 0;
    }

    return wait_queue_pop(resource, front);
}

static void wait_queue_remove(Resource *resource, const char *txn_id)
{
    int write = resource->wq_head;

    for (int read = resource->wq_head; read < resource->wq_tail; read++) {
        if (strcmp(resource->wait_queue[read], txn_id) != 0) {
            if (write != read) {
                copy_name_local(resource->wait_queue[write], resource->wait_queue[read]);
            }
            write++;
        }
    }

    resource->wq_tail = write;
    if (resource->wq_head >= resource->wq_tail) {
        resource->wq_head = 0;
        resource->wq_tail = 0;
    }
}

static void remove_from_all_wait_queues(Simulator *s, const char *txn_id)
{
    for (int i = 0; i < s->n_resources; i++) {
        wait_queue_remove(&s->resources[i], txn_id);
    }
}

static void unblock_next_waiter(Simulator *s, int resource_index, int time)
{
    Resource *resource = &s->resources[resource_index];
    char txn_id[MAX_NAME];

    while (wait_queue_peek(resource, txn_id)) {
        int txn_index = find_txn(s, txn_id);
        if (txn_index < 0) {
            wait_queue_pop(resource, txn_id);
            continue;
        }

        Transaction *txn = &s->txns[txn_index];
        if (txn->state != TXN_WAITING) {
            wait_queue_pop(resource, txn_id);
            continue;
        }
        if (strcmp(txn->waiting_for, resource->id) != 0) {
            wait_queue_pop(resource, txn_id);
            continue;
        }

        if (txn->wait_start >= 0) {
            txn->total_wait += time - txn->wait_start;
        }
        txn->state = TXN_ACTIVE;
        txn->waiting_for[0] = '\0';
        txn->wait_start = -1;

        sim_log_event("t=%d UNBLOCK %s retry %s\n", time, txn->id, resource->id);
        return;
    }
}

LockResult txn_lock(Simulator *s, int txn_index, int resource_index, int time)
{
    if (!valid_txn_index(s, txn_index) || !valid_resource_index(s, resource_index)) {
        fprintf(stderr, "txn_lock: invalid transaction/resource index\n");
        return LOCK_RESULT_2PL_VIOLATION;
    }

    Transaction *txn = &s->txns[txn_index];
    Resource *resource = &s->resources[resource_index];

    if (strcmp(resource->owner, txn->id) == 0) {
        sim_log_event("t=%d GRANT %s already owns %s\n", time, txn->id, resource->id);
        return LOCK_RESULT_GRANTED;
    }

    if (txn->phase == PHASE_SHRINKING) {
        sim_log_event("t=%d 2PL_VIOLATION %s cannot lock %s after unlock\n",
               time, txn->id, resource->id);
        return LOCK_RESULT_2PL_VIOLATION;
    }

    if (resource->owner[0] == '\0') {
        char front_waiter[MAX_NAME];

        if (wait_queue_peek(resource, front_waiter) && strcmp(front_waiter, txn->id) != 0) {
            txn->state = TXN_WAITING;
            copy_name_local(txn->waiting_for, resource->id);
            if (txn->wait_start < 0) {
                txn->wait_start = time;
            }
            if (!wait_queue_push(resource, txn->id)) {
                fprintf(stderr, "txn_lock: wait queue full for resource %s\n", resource->id);
            }
            sim_log_event("t=%d BLOCK %s waits behind %s for %s\n",
                   time, txn->id, front_waiter, resource->id);
            return LOCK_RESULT_BLOCKED;
        }

        wait_queue_pop_if_front(resource, txn->id);
        if (!txn_add_lock(txn, resource_index)) {
            fprintf(stderr, "txn_lock: held lock list full for %s\n", txn->id);
            return LOCK_RESULT_BLOCKED;
        }
        copy_name_local(resource->owner, txn->id);
        sim_log_event("t=%d GRANT %s -> %s\n", time, txn->id, resource->id);
        return LOCK_RESULT_GRANTED;
    }

    txn->state = TXN_WAITING;
    copy_name_local(txn->waiting_for, resource->id);
    if (txn->wait_start < 0) {
        txn->wait_start = time;
    }

    if (!wait_queue_push(resource, txn->id)) {
        fprintf(stderr, "txn_lock: wait queue full for resource %s\n", resource->id);
    }

    sim_log_event("t=%d BLOCK %s waits for %s owned by %s\n",
           time, txn->id, resource->id, resource->owner);
    return LOCK_RESULT_BLOCKED;
}

void txn_unlock(Simulator *s, int txn_index, int resource_index, int time)
{
    if (!valid_txn_index(s, txn_index) || !valid_resource_index(s, resource_index)) {
        fprintf(stderr, "txn_unlock: invalid transaction/resource index\n");
        return;
    }

    Transaction *txn = &s->txns[txn_index];
    Resource *resource = &s->resources[resource_index];

    if (strcmp(resource->owner, txn->id) != 0) {
        return;
    }

    resource->owner[0] = '\0';
    txn_remove_lock(txn, resource_index);
    txn->phase = PHASE_SHRINKING;

    sim_log_event("t=%d RELEASE %s -> %s\n", time, txn->id, resource->id);
    unblock_next_waiter(s, resource_index, time);
}

void txn_unlock_all(Simulator *s, int txn_index, int time)
{
    if (!valid_txn_index(s, txn_index)) {
        fprintf(stderr, "txn_unlock_all: invalid transaction index\n");
        return;
    }

    Transaction *txn = &s->txns[txn_index];

    while (txn->n_held > 0) {
        int resource_index = txn->held[txn->n_held - 1];
        txn_unlock(s, txn_index, resource_index, time);
    }

    remove_from_all_wait_queues(s, txn->id);
    txn->waiting_for[0] = '\0';
    txn->wait_start = -1;
}

void txn_commit(Simulator *s, int txn_index, int time)
{
    if (!valid_txn_index(s, txn_index)) {
        fprintf(stderr, "txn_commit: invalid transaction index\n");
        return;
    }

    Transaction *txn = &s->txns[txn_index];
    if (txn->state == TXN_WAITING) {
        sim_log_event("t=%d SKIP_COMMIT %s still waiting for %s\n",
               time, txn->id, txn->waiting_for);
        return;
    }

    txn_unlock_all(s, txn_index, time);
    txn->state = TXN_COMMITTED;
    txn->end_time = time;
    s->last_commit_time = time;

    sim_log_event("t=%d COMMIT %s\n", time, txn->id);
}
