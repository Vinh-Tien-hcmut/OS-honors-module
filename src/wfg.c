#include "deadlock.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
- case: lock resource nó đang own thì sao?
*/


/* ==================== wfg_rebuild ==================== */
/* ===================================================== */

void wfg_rebuild(Simulator *s)
{
    if (s == NULL) {
        fprintf(stderr, "Error (wfg_rebuild): simulator s is NULL");
        exit(EXIT_FAILURE);
    }

    Transaction* txns = s->txns;
    int num_txns = s->n_txns;
    Resource* resources = s->resources;
    int num_resources = s->n_resources;
    WaitForGraph* wfg = &(s->wfg);

    // clear wait-for graph.
    for (int i = 0; i < MAX_TXN; i++)
        memset(wfg->adj[i], 0, MAX_TXN*sizeof(int));

    for (int i = 0; i < num_txns; i++)
    {
        Transaction* txn = &(txns[i]);
        if (txn->state == TXN_WAITING)
        {
            // for each WAITING txn, find resource in waiting_for.
            char* waiting_resrc_id = txn->waiting_for;
            int waiting_resrc_idx = find_resource(s, waiting_resrc_id);
            
            // if fail to find resource then terminate
            if (waiting_resrc_idx == -1) {
                fprintf(stderr, "Error (wfg_rebuild): failed to find waiting resouce %s of transcation %s", waiting_resrc_id, txn->id);
                exit(EXIT_FAILURE);
            }

            Resource* waiting_resrc = &(resources[waiting_resrc_idx]);

            // find owner of that resource
            char* owner_id = waiting_resrc->owner;
            int owner_idx = find_txn(s, owner_id);
            
            // if fail to find owner then continue
            if (owner_idx == -1) {
                // fprintf(stderr, "Error (wfg_rebuild): failed to find txn %s owning resouce %s", owner_id, waiting_resrc_id);
                // exit(EXIT_FAILURE);
                continue;
            }

            // if resource has owner, add edge waiting_txn -> owner_txn.
            wfg->adj[i][owner_idx] = 1;

            // log WAIT_FOR_EDGE for demo/report.
            printf("t=%d WAIT_FOR_EDGE %s -> %s\n", s->current_time, txn->id, owner_id);
        }
    }

}


/* ==================== wfg_has_cycle ==================== */
/* ======================================================= */

/*
DFS cycle detection.
Return cycle length (0 if no cycle) and fill cycle[].
*/
static int _dfs_detect_cycle(const int adj[MAX_TXN][MAX_TXN], int n_txns, int *cycle)
{
    if (adj == NULL || cycle == NULL) {
        fprintf(stderr, "Error (_dfs_detect_cycle): input adjacency matrix and cycle must not be NULL");
        exit(EXIT_FAILURE);
    }
    if (n_txns < 0) {
        fprintf(stderr, "Error (_dfs_detect_cycle): number of transcation must be > 0");
        exit(EXIT_FAILURE);
    }

    // Tracks node states: 0 = unvisited, 1 = visiting, 2 = fully processed
    int visited[n_txns];
    memset(visited, 0, sizeof(visited));

    // Internal tracker for DFS traversal
    int dfs_stack[n_txns];
    int top = -1;

    // Track the next neighbor index to visit for each node to avoid re-exploring
    int next_neighbor[n_txns];
    memset(next_neighbor, 0, sizeof(next_neighbor));

    // Outer loop to handle disconnected components in the Wait-For Graph
    for (int start_node = 0; start_node < n_txns; start_node++) {
        if (visited[start_node] != 0) continue;

        // Push start_node onto the traversal stack
        top++;
        dfs_stack[top] = start_node;
        visited[start_node] = 1; // Mark as currently visiting

        while (top >= 0) {
            int curr = dfs_stack[top];

            // Explore neighbors of 'curr' starting from where we left off
            int found_unvisited_neighbor = 0;
            for (int i = next_neighbor[curr]; i < n_txns; i++) {
                next_neighbor[curr] = i + 1; // Save progress

                if (adj[curr][i] == 1) {
                    if (visited[i] == 0) {
                        // Case 1: Unvisited neighbor -> Push to stack & dive deeper
                        top++;
                        dfs_stack[top] = i;
                        visited[i] = 1;
                        found_unvisited_neighbor = 1;
                        break; // Break the neighbor loop to process the new top element
                    } 
                    else if (visited[i] == 1) {
                        // Case 2: Visiting neighbor -> True back-edge (Cycle Found!) 
                        
                        // Extract the cycle elements from dfs_stack into the output stack
                        int cycle_len = 0;
                        int cycle_start_idx = -1;

                        // Find where node 'i' starts in our current path
                        for (int j = 0; j <= top; j++) {
                            if (dfs_stack[j] == i) {
                                cycle_start_idx = j;
                                break;
                            }
                        }

                        // Fill the user-provided stack with the exact cycle path
                        for (int j = cycle_start_idx; j <= top; j++) {
                            cycle[cycle_len] = dfs_stack[j];
                            cycle_len++;
                        }
                        cycle[cycle_len] = i;

                        return cycle_len; // Return the length of the detected cycle
                    }
                    // Case 3: visited[i] == 2 -> Fully processed node, ignore cross-edge
                }
            }

            // If all neighbors of 'curr' have been fully explored, pop it
            if (!found_unvisited_neighbor) {
                visited[curr] = 2; // Mark as fully processed
                top--; // Pop from stack
            }
        }
    }

    return 0; // No cycle detected in the entire graph
}


int wfg_has_cycle(const Simulator *s, int *cycle, int *cycle_len)
{
    if (s == NULL || cycle == NULL || cycle_len == NULL) {
        fprintf(stderr, "Error (wfg_has_cycle): Input simulator, cycle and cycle_len must not be NULL");
        exit(EXIT_FAILURE);
    }

    // implement DFS cycle detection.
    // fill cycle[] with transaction indexes in the cycle.
    // set cycle_len and return 1 if cycle exists, else return 0.
    memset(cycle, -1, sizeof(int)*(s->n_txns + 1));
    *cycle_len = _dfs_detect_cycle(s->wfg.adj, s->n_txns, cycle);
    return (*cycle_len != 0);
}


/* ==================== select_victim ==================== */
/* ======================================================= */

static int _more_potential_victim(const Transaction* t1, const Transaction* t2)
{
    if (t1 == NULL || t2 == NULL) {
        fprintf(stderr, "Error (_more_potential_victim): invalid parameters, t1 and t2 must not be NULL.");
        exit(EXIT_FAILURE);
    }

    // choose victim by policy:
    // 1. lowest deadlock_priority
    // 2. fewest held locks (n_held)
    // 3. larger txn_id for deterministic tie-break
    if (t1->deadlock_priority == t2->deadlock_priority) {
        if (t1->n_held == t2->n_held)
            return strcmp(t1->id, t2->id) > 0;
        return t1->n_held < t2->n_held;
    }
    return t1->deadlock_priority < t2->deadlock_priority;
}


int select_victim(const Simulator *s, const int *cycle, int cycle_len)
{
    if (s == NULL || cycle == NULL) {
        fprintf(stderr, "Error (select_victim): Input simulator and cycle must not be NULL");
        exit(EXIT_FAILURE);
    }
    if (cycle_len <= 0) {
        fprintf(stderr, "Error (select_victim): Input cycle must have length > 0");
        exit(EXIT_FAILURE);
    }

    // choose victim by given policy
    
    const Transaction* txns = s->txns;
    int victim_idx = cycle[0];
    const Transaction* victim = &(txns[victim_idx]);

    for (int i = 1; i < cycle_len; i++) {
        int tnx_idx = cycle[i];
        const Transaction* txn = &(txns[tnx_idx]);
        if (_more_potential_victim(txn, victim)) {
            victim = txn;
            victim_idx = tnx_idx;
        }
    }

    return victim_idx;
}


/* ==================== detect_and_resolve ==================== */
/* ============================================================ */

static void _reset_victim(Transaction* victim, int time)
{
    if (victim == NULL) {
        fprintf(stderr, "Error (_reset_victim): victim must not be NULL");
        exit(EXIT_FAILURE);
    }

    victim->pc = 0;
    victim->phase = PHASE_GROWING;
    victim->state = TXN_RESTARTED;
    victim->ready_at = time + 1;
    victim->last_start_time = time + 1;
    victim->rollback_count++;
    victim->restart_count++;
}


int detect_and_resolve(Simulator *s, int time)
{
    if (s == NULL) {
        fprintf(stderr, "Error (detect_and_resolve): Input simulator must not be NULL");
        exit(EXIT_FAILURE);
    }

    s->metrics.deadlock_checks++;    // increment deadlock_checks.

    // rebuild WFG and detect cycle.
    wfg_rebuild(s);
    int cycle[s->n_txns + 1];
    int cycle_len = 0;
    if (!wfg_has_cycle(s, cycle, &cycle_len))   // if no cycle, return 0.
        return 0;
    
    // choose victim and increment deadlocks_detected.
    s->metrics.deadlocks_detected++;
    int victim_idx = select_victim(s, cycle, cycle_len);
    Transaction* victim = &(s->txns[victim_idx]);

    metrics_record_rollback(s, victim);         // call metrics_record_rollback() before releasing locks.
    txn_unlock_all(s, victim_idx, time);        // release victim locks.

    // reset victim pc=0, phase=GROWING, state=TXN_RESTARTED.
    // set victim ready_at = time + 1 and increment restart_count.
    _reset_victim(victim, time);

    return 1;
}
