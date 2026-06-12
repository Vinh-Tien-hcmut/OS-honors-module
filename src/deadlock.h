#ifndef DEADLOCK_H
#define DEADLOCK_H

/*
 * Skeleton only.
 * Read docs/design.md before implementing.
 * Each module keeps function names and TODOs so devs can split work cleanly.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_TXN 64
#define MAX_RESOURCE 64
#define MAX_EVENTS 256
#define MAX_NAME 32
#define MAX_TICKS 10000

#define DEADLOCK_PRIORITY_LOW (-5)
#define DEADLOCK_PRIORITY_NORMAL 0
#define DEADLOCK_PRIORITY_HIGH 5

typedef enum {
    LOCK_X
} LockType;

typedef enum {
    ACTION_LOCK,
    ACTION_UNLOCK,
    ACTION_COMMIT
} ActionType;

typedef enum {
    TXN_ACTIVE,
    TXN_WAITING,
    TXN_COMMITTED,
    TXN_ABORTED,
    TXN_RESTARTED
} TxnState;

typedef enum {
    PHASE_GROWING,
    PHASE_SHRINKING
} TxnPhase;

typedef enum {
    LOCK_RESULT_GRANTED,
    LOCK_RESULT_BLOCKED,
    LOCK_RESULT_2PL_VIOLATION
} LockResult;

typedef struct {
    int time;
    char txn_id[MAX_NAME];
    ActionType action;
    char resource_id[MAX_NAME];
    LockType lock_type;
    int deadlock_priority;
} Event;

typedef struct {
    char id[MAX_NAME];

    Event actions[MAX_EVENTS];
    int n_actions;
    int pc;

    TxnState state;
    TxnPhase phase;

    int start_time;
    int last_start_time;
    int end_time;
    int ready_at;

    int rollback_count;
    int restart_count;

    int deadlock_priority;
    int last_rollback_cost;

    int held[MAX_RESOURCE];
    int n_held;

    char waiting_for[MAX_NAME];
    int wait_start;
    int total_wait;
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
    int deadlock_checks;
    int rollbacks;
    int committed;
    int total_rollback_cost;

    double avg_completion_time;
    double avg_latency;
    double avg_wait_time;
    double avg_rollback_cost;
    double throughput;
} Metrics;

typedef struct {
    Transaction txns[MAX_TXN];
    int n_txns;

    Resource resources[MAX_RESOURCE];
    int n_resources;

    WaitForGraph wfg;
    Metrics metrics;

    int current_time;
    int min_start_time;
    int last_commit_time;
} Simulator;

void sim_init(Simulator *s);
int load_transactions(Simulator *s, const char *csv_path);
int append_action(Transaction *txn, const Event *event);
int find_txn(const Simulator *s, const char *id);
int find_resource(const Simulator *s, const char *id);
int get_or_create_txn(Simulator *s, const char *id, int start_time, int deadlock_priority);
int get_or_create_resource(Simulator *s, const char *id);

LockResult txn_lock(Simulator *s, int txn_index, int resource_index, int time);
void txn_unlock(Simulator *s, int txn_index, int resource_index, int time);
void txn_unlock_all(Simulator *s, int txn_index, int time);
void txn_commit(Simulator *s, int txn_index, int time);

void wfg_rebuild(Simulator *s);
int wfg_has_cycle(const Simulator *s, int *cycle, int *cycle_len);
int select_victim(const Simulator *s, const int *cycle, int cycle_len);
int detect_and_resolve(Simulator *s, int time);

void run_simulation(Simulator *s);
void metrics_record_rollback(Simulator *s, Transaction *victim);
void metrics_finalize(Simulator *s);
void print_metrics(const Simulator *s);
void save_metrics_csv(const Simulator *s, const char *path);

#endif
