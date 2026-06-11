#include "deadlock.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// Resource* get_resrc_by_name(Simulator *s, char name[MAX_NAME]) {
//     Resource* resources = s->resources;
//     int num_resources = s->n_resources;
//     for (int i = 0; i < num_resources; i++) {
//         Resource *resrc = &(resources[i]);
//         if (strcmp(resrc->id, name) == 0)
//             return resrc;
//     }
//     return NULL;
// }

/*
- case: lock resource nó đang own thì sao?
*/

void wfg_rebuild(Simulator *s)
{
    Transaction* txns = s->txns;
    int num_txns = s->n_txns;
    Resource* resources = s->resources;
    int num_resources = s->n_resources;
    WaitForGraph* wfg = &(s->wfg);

    // TODO(Dev 3): clear wait-for graph.
    for (int i = 0; i < MAX_TXN; i++)
        memset(wfg->adj[i], 0, MAX_TXN*sizeof(int));

    
    // int waiting_resrcs_vector[num_txns];
    for (int i = 0; i < num_txns; i++)
    {
        Transaction* txn = &(txns[i]);
        if (txn->state == TXN_WAITING)
        {
            // for each WAITING txn, find resource in waiting_for.
            char* waiting_resrc_id = txn->waiting_for;
            int waiting_resrc_idx = find_resource(s, waiting_resrc_id);
            // fail-finding guard
            if (waiting_resrc_idx == -1) {
                fprintf(stderr, "wfg_rebuild: failed to find waiting resouce %s of transcation %s", waiting_resrc_id, txn->id);
                exit(EXIT_FAILURE);
            }
            Resource* waiting_resrc = &(resources[waiting_resrc_idx]);

            // find owner of that resource
            char* owner_id = waiting_resrc->owner;
            int owner_idx = find_txn(s, owner_id);
            // fail-finding guard
            if (owner_idx == -1) {
                fprintf(stderr, "wfg_rebuild: failed to find txn %s owning resouce %s", owner_id, waiting_resrc_id);
                exit(EXIT_FAILURE);
            }

            // if resource has owner, add edge waiting_txn -> owner_txn.
            wfg->adj[i][owner_idx] = 1;

            // log WAIT_FOR_EDGE for demo/report.
            printf("WAIT_FOR_EDGE %s -> %s\n", txn->id, owner_id);
        }
    }

}

/*
Return cycle length (0 if no cycle) and fill stack[]
*/
int _dfs_detect_cycle(int **adj, int n_txns, int *cycle) {
    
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
    // implement DFS cycle detection.
    // fill cycle[] with transaction indexes in the cycle.
    // set cycle_len and return 1 if cycle exists, else return 0.
    memset(cycle, -1, sizeof(int)*(s->n_txns));
    *cycle_len = _dfs_detect_cycle(s->wfg.adj, s->n_txns, cycle);
    return (*cycle_len != 0);
}

int _more_potential_victim(Transaction* t1, Transaction* t2) {
    if (t1 == NULL || t2 == NULL) {
        fprintf(stderr, "_more_potential_victim: invalid parameters, t1 and t2 must not be NULL.");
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
    // choose victim by given policy
    Transaction* txns = s->txns;
    int victim_idx = cycle[0];
    Transaction* victim = &(txns[victim_idx]);
    
    for (int i = 1; i < cycle_len; i++) {
        int tnx_idx = cycle[i];
        Transaction* txn = &(txns[tnx_idx]);
        if (_more_potential_victim(txn, victim)) {
            victim = txn;
            victim_idx = tnx_idx;
        }
    }

    return victim_idx;
}

void _reset_victim(Transaction* victim, int time) {
    victim->pc = 0;
    victim->phase = PHASE_GROWING;
    victim->state = TXN_RESTARTED;
    victim->ready_at = time + 1;
    // victim->last_start_time = time + 1;
    victim->rollback_count++;
    victim->restart_count++;
}

int detect_and_resolve(Simulator *s, int time)
{
    // TODO(Dev 3): increment deadlock_checks.
    s->metrics.deadlock_checks++;
    // TODO(Dev 3): rebuild WFG and detect cycle.
    wfg_rebuild(s);
    // TODO(Dev 3): if no cycle, return 0.
    int cycle[s->n_txns];
    int cycle_len = 0;
    if (!wfg_has_cycle(s, cycle, cycle_len))
        return 0;
    // TODO(Dev 3): choose victim and increment deadlocks_detected.
    int victim_idx = select_victim(s, cycle, cycle_len);
    Transaction* victim = &(s->txns[victim_idx]);
    // TODO(Dev 3): call metrics_record_rollback() before releasing locks.
    metrics_record_rollback(s, victim);
    // TODO(Dev 3): release victim locks.
    txn_unlock_all(s, victim_idx, time);
    // TODO(Dev 3): reset victim pc=0, phase=GROWING, state=TXN_RESTARTED.
    // TODO(Dev 3): set victim ready_at = time + 1 and increment restart_count.
    _reset_victim(victim, time);
}
