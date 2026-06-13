#include "src/deadlock.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

int tests_failed = 0;

#define ASSERT_TRUE(expr, msg) \
    do { \
        if (!(expr)) { \
            printf("  [FAIL] %s (Line %d): %s\n", __FILE__, __LINE__, msg); \
            tests_failed++; \
        } else { \
            printf("  [OK] %s\n", msg); \
        } \
    } while (0)


void own (Transaction *t, Resource *r);
void wait_for (Transaction *t, Resource *r);
void reset_sim();
int is_equal_sqr_matrices(const int m1[MAX_TXN][MAX_TXN], const int m2[MAX_TXN][MAX_TXN], int n);
int is_equal_int_array(const int arr1[MAX_TXN+1], const int arr2[MAX_TXN+1], int n);


void test_01()
{
    Simulator s;
    memset(&s, 0, sizeof(s));
    Transaction *txns = s.txns;
    int *n_txns = &(s.n_txns);
    Resource *resources = &(s.resources);
    int *n_resources = &(s.n_resources);
    int cycle[MAX_TXN + 1];
    int cycle_len = 0;

    // T1
    *n_txns = 1;

    Transaction *t1 = &(txns[0]);
    Resource *r1 = &(resources[0]);
    own(t1, r1);

    wfg_rebuild(&s);

    int expected_1[MAX_TXN][MAX_TXN];
    memset(expected_1, 0, sizeof(expected_1));

    ASSERT_TRUE(is_equal_sqr_matrices(s.wfg.adj, expected_1, 1), "");
    ASSERT_TRUE(!wfg_has_cycle(&s, cycle, &cycle_len), "");

    // T1 -> T2
    *n_txns = 2;

    Transaction *t2 = &(txns[1]);
    Resource *r2 = &(resources[1]);
    own(t2, r2);
    wait_for(t1, r2);

    wfg_rebuild(&s);

    int expected_2[MAX_TXN][MAX_TXN];
    memset(expected_2, 0, sizeof(expected_2));
    expected_2[0][1] = 1;

    ASSERT_TRUE(is_equal_sqr_matrices(s.wfg.adj, expected_2, 2), "");
    ASSERT_TRUE(!wfg_has_cycle(&s, cycle, &cycle_len), "");
}

void test_02()
{
    Simulator s;
    memset(&s, 0, sizeof(s));
    Transaction *txns = s.txns;
    int *n_txns = &(s.n_txns);
    Resource *resources = &(s.resources);
    int *n_resources = &(s.n_resources);
    int cycle[MAX_TXN + 1];
    int cycle_len = 0;

    // T1 -> T2 -> T3
    *n_txns = 3;

    Transaction *t1 = &(txns[0]);
    Transaction *t2 = &(txns[1]);
    Transaction *t3 = &(txns[2]);
    Resource *r2 = &(resources[1]);
    Resource *r3 = &(resources[2]);
    
    own(t2, r2);
    own(t3, r3);
    wait_for(t1, r2);
    wait_for(t2, r3);
    
    wfg_rebuild(&s);

    int expected_1[MAX_TXN][MAX_TXN];
    memset(expected_1, 0, sizeof(expected_1));
    expected_1[0][1] = 1;
    expected_1[1][2] = 1;

    ASSERT_TRUE(is_equal_sqr_matrices(s.wfg.adj, expected_1, 3), "");
    ASSERT_TRUE(!wfg_has_cycle(&s, cycle, &cycle_len), "");

    // T1 -> T2 -> T3 -> T4 -> T5
    *n_txns = 5;

    Transaction *t4 = &(txns[3]);
    Transaction *t5 = &(txns[4]);
    Resource *r4 = &(resources[3]);
    Resource *r5 = &(resources[4]);

    own(t4, r4);
    own(t5, r5);
    wait_for(t3, r4);
    wait_for(t4, r5);
    
    wfg_rebuild(&s);

    int expected_2[MAX_TXN][MAX_TXN];
    memset(expected_2, 0, sizeof(expected_2));
    expected_2[0][1] = 1;
    expected_2[1][2] = 1;
    expected_2[2][3] = 1;
    expected_2[3][4] = 1;

    ASSERT_TRUE(is_equal_sqr_matrices(s.wfg.adj, expected_2, 5), "");
    ASSERT_TRUE(!wfg_has_cycle(&s, cycle, &cycle_len), "");
}

void test_03()
{
    Simulator s;
    memset(&s, 0, sizeof(s));
    Transaction *txns = s.txns;
    int *n_txns = &(s.n_txns);
    Resource *resources = &(s.resources);
    int *n_resources = &(s.n_resources);
    int cycle[MAX_TXN + 1];
    memset(cycle, -1, sizeof(cycle));
    int cycle_len = 0;

    // T1 <-> T2
    *n_txns = 2;

    Transaction *t1 = &(txns[0]);
    Transaction *t2 = &(txns[1]);
    Resource *r1 = &(resources[0]);
    Resource *r2 = &(resources[1]);
    
    own(t1, r1);
    own(t2, r2);
    wait_for(t1, r2);
    wait_for(t2, r1);
    
    wfg_rebuild(&s);

    int expected_adj[MAX_TXN][MAX_TXN];
    memset(expected_adj, 0, sizeof(expected_adj));
    expected_adj[0][1] = 1;
    expected_adj[1][0] = 1;

    ASSERT_TRUE(is_equal_sqr_matrices(s.wfg.adj, expected_adj, 2), "");
    ASSERT_TRUE(wfg_has_cycle(&s, cycle, &cycle_len), "");
    ASSERT_TRUE(cycle_len == 2, "");
    ASSERT_TRUE(is_equal_int_array(cycle, (int[]){0, 1, 0}, 3), "");

    t1->deadlock_priority = DEADLOCK_PRIORITY_HIGH;
    t2->deadlock_priority = DEADLOCK_PRIORITY_LOW;

    ASSERT_TRUE(select_victim(&s, cycle, cycle_len) == 1, "");
}

void test_04()
{
    Simulator s;
    memset(&s, 0, sizeof(s));
    Transaction *txns = s.txns;
    int *n_txns = &(s.n_txns);
    Resource *resources = &(s.resources);
    int *n_resources = &(s.n_resources);
    int cycle[MAX_TXN + 1];
    memset(cycle, -1, sizeof(cycle));
    int cycle_len = 0;

    // T1 -> T2
    // ^     /
    //  \   v
    //   T3

    *n_txns = 3;

    Transaction *t1 = &(txns[0]);
    Transaction *t2 = &(txns[1]);
    Transaction *t3 = &(txns[2]);
    Resource *r1 = &(resources[0]);
    Resource *r2 = &(resources[1]);
    Resource *r3 = &(resources[2]);

    own(t1, r1);
    own(t2, r2);
    own(t3, r3);
    wait_for(t1, r2);
    wait_for(t2, r3);
    wait_for(t3, r1);
    
    int expected[MAX_TXN][MAX_TXN];
    memset(expected, 0, sizeof(expected));
    expected[0][1] = 1;
    expected[1][2] = 1;
    expected[2][0] = 1;

    ASSERT_TRUE(is_equal_sqr_matrices(s.wfg.adj, expected, 3), "");
    ASSERT_TRUE(wfg_has_cycle(&s, cycle, &cycle_len), "");
    ASSERT_TRUE(cycle_len == 3, "");
    ASSERT_TRUE(is_equal_int_array(cycle, (int[]){0, 1, 2, 0}, 4), "");

    t1->deadlock_priority = DEADLOCK_PRIORITY_LOW;
    t2->deadlock_priority = DEADLOCK_PRIORITY_LOW;
    t3->deadlock_priority = DEADLOCK_PRIORITY_HIGH;
    t1->n_held = 1;
    t2->n_held = 2;

    ASSERT_TRUE(select_victim(&s, cycle, cycle_len) == 0, "");
}

void test_05()
{
    Simulator s;
    memset(&s, 0, sizeof(s));
    Transaction *txns = s.txns;
    int *n_txns = &(s.n_txns);
    Resource *resources = &(s.resources);
    int *n_resources = &(s.n_resources);
    int cycle[MAX_TXN + 1];
    memset(cycle, -1, sizeof(cycle));
    int cycle_len = 0;

    // T1 -> T2 -> T3
    //       ^      |
    //       |      v
    //       T5 <- T4

    *n_txns = 5;
    
    Transaction *t1 = &(txns[0]);
    Transaction *t2 = &(txns[1]);
    Transaction *t3 = &(txns[2]);
    Transaction *t4 = &(txns[3]);
    Transaction *t5 = &(txns[4]);
    Resource *r2 = &(resources[1]);
    Resource *r3 = &(resources[2]);
    Resource *r4 = &(resources[3]);
    Resource *r5 = &(resources[4]);
    
    own(t2, r2);
    own(t3, r3);
    own(t4, r4);
    own(t5, r5);
    wait_for(t1, r2);
    wait_for(t2, r3);
    wait_for(t3, r4);
    wait_for(t4, r5);
    wait_for(t5, r2);
    
    wfg_rebuild(&s);

    int expected_adj[MAX_TXN][MAX_TXN];
    memset(expected_adj, 0, sizeof(expected_adj));
    expected_adj[0][1] = 1;
    expected_adj[1][2] = 1;
    expected_adj[2][3] = 1;
    expected_adj[3][4] = 1;
    expected_adj[4][1] = 1;

    ASSERT_TRUE(is_equal_sqr_matrices(s.wfg.adj, expected_adj, 5), "");
    ASSERT_TRUE(wfg_has_cycle(&s, cycle, &cycle_len), "");
    ASSERT_TRUE(cycle_len == 4, "");
    ASSERT_TRUE(is_equal_int_array(cycle, (int[]){1, 2, 3, 4, 1}, 5), "");

    t1->deadlock_priority = DEADLOCK_PRIORITY_NORMAL;
    t2->deadlock_priority = DEADLOCK_PRIORITY_NORMAL;
    t3->deadlock_priority = DEADLOCK_PRIORITY_NORMAL;
    t4->deadlock_priority = DEADLOCK_PRIORITY_NORMAL;
    t5->deadlock_priority = DEADLOCK_PRIORITY_NORMAL;
    t1->n_held = 0;
    t2->n_held = 1;
    t3->n_held = 1;
    t4->n_held = 1;
    t5->n_held = 2;
    strcpy(t1->id, "T1");
    strcpy(t2->id, "T2");
    strcpy(t3->id, "T3");
    strcpy(t4->id, "T4");
    strcpy(t5->id, "T5");
    
    ASSERT_TRUE(select_victim(&s, cycle, cycle_len) == 3, "");
}
