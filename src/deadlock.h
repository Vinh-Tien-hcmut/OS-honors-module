#ifndef DEADLOCK_H
#define DEADLOCK_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_TXN      64
#define MAX_RESOURCE 64
#define MAX_EVENTS  256
#define MAX_NAME 32

typedef enum { LOCK_X = 0 } LockType;
typedef enum { TXN_ACTIVE, TXN_WAITING, TXN_COMMITTED, TXN_ABORTED } TxnState;
typedef enum { ACTION_LOCK, ACTION_UNLOCK, ACTION_COMMIT } ActionType;

typedef struct {
    int time;
    char txn_id[MAX_NAME];
    ActionType action;
    char resource_id[MAX_NAME];
    LockType lock_type;
} Event;

typedef struct {
    char id[MAX_NAME];
    TxnState state;
    int start_time;
    int last_start_time;
    int end_time;
    int wait_start;
    int total_wait;
    int rollback_count;
    int held[MAX_RESOURCE];
    int n_held;
    char waiting_for[MAX_NAME];
} Transaction;

typedef struct {
    char id[MAX_NAME];
    char owner[MAX_NAME];
    char wait_queue[MAX_TXN][MAX_NAME];
    int wq_head;
    int wq_tail;
} Resource;

typedef struct {
    int adj[MAX_TXN][MAX_TXN];
    int n;
} WaitForGraph;

typedef struct {
    int deadlocks_detected;
    int rollbacks;
    int committed;
    double avg_completion_time;
    double avg_wait_time;
    double throughput;
} Metrics;

typedef struct {
    Transaction txns[MAX_TXN];
    int n_txns;
    Resource resources[MAX_RESOURCE];
    int n_resources;
    Event events[MAX_EVENTS];
    int n_events;
    WaitForGraph wfg;
    Metrics metrics;
    int current_time;
    FILE *log;
} Simulator;

static inline void copy_name(char *dst, const char *src)
{
    strncpy(dst, src, MAX_NAME - 1);
    dst[MAX_NAME - 1] = '\0';
}

void sim_init(Simulator *s, const char *log_path);
void sim_close(Simulator *s);
int load_events(Simulator *s, const char *csv_path);
int find_txn(Simulator *s, const char *id);
int find_resource(Simulator *s, const char *id);
int get_or_create_txn(Simulator *s, const char *id, int time);
int get_or_create_resource(Simulator *s, const char *id);
int txn_lock(Simulator *s, int ti, int ri, int time);
void txn_unlock(Simulator *s, int ti, int ri, int time);
void txn_unlock_all(Simulator *s, int ti, int time);
void txn_commit(Simulator *s, int ti, int time);
void wfg_rebuild(Simulator *s);
int wfg_has_cycle(Simulator *s, int *cycle, int *cycle_len);
int detect_and_resolve(Simulator *s, int time);
void run_simulation(Simulator *s);
void print_metrics(Simulator *s);
void save_metrics_csv(Simulator *s, const char *path);
const char *txn_state_name(TxnState state);

#endif
