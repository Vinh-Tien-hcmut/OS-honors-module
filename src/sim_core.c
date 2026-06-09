#include "deadlock.h"

static void trim(char *s)
{
    char *start = s;
    size_t len;

    while (*start == ' ' || *start == '\t')
        start++;
    len = strlen(start);
    if (start != s)
        memmove(s, start, len + 1);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t'))
        s[--len] = '\0';
}

static int split_csv(char *line, char fields[][MAX_NAME], int max_fields)
{
    int n = 0;
    char *start = line;

    for (char *p = line; ; p++) {
        if (*p == ',' || *p == '\0') {
            size_t len = (size_t)(p - start);
            if (n < max_fields) {
                if (len >= MAX_NAME) {
                    len = MAX_NAME - 1;
                }
                memcpy(fields[n], start, len);
                fields[n][len] = '\0';
                trim(fields[n]);
                n++;
            }
            if (*p == '\0') {
                break;
            }
            start = p + 1;
        }
    }

    return n;
}

void sim_init(Simulator *s, const char *log_path)
{
    memset(s, 0, sizeof(*s));
    s->current_time = 0;
    s->log = fopen(log_path, "w");
    if (!s->log) {
        perror("fopen log");
        exit(1);
    }
    fprintf(s->log, "Two-Phase Locking database deadlock simulation\n\n");
}

void sim_close(Simulator *s)
{
    if (s->log) {
        fclose(s->log);
        s->log = NULL;
    }
}

const char *txn_state_name(TxnState state)
{
    switch (state) {
    case TXN_ACTIVE:
        return "ACTIVE";
    case TXN_WAITING:
        return "WAITING";
    case TXN_COMMITTED:
        return "COMMITTED";
    case TXN_ABORTED:
        return "ABORTED";
    default:
        return "UNKNOWN";
    }
}

int find_txn(Simulator *s, const char *id)
{
    for (int i = 0; i < s->n_txns; i++) {
        if (strcmp(s->txns[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

int find_resource(Simulator *s, const char *id)
{
    for (int i = 0; i < s->n_resources; i++) {
        if (strcmp(s->resources[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

int get_or_create_txn(Simulator *s, const char *id, int time)
{
    int i = find_txn(s, id);
    if (i >= 0) {
        return i;
    }
    if (s->n_txns >= MAX_TXN) {
        fprintf(stderr, "Too many transactions\n");
        exit(1);
    }

    i = s->n_txns++;
    memset(&s->txns[i], 0, sizeof(s->txns[i]));
    copy_name(s->txns[i].id, id);
    s->txns[i].state = TXN_ACTIVE;
    s->txns[i].start_time = time;
    s->txns[i].last_start_time = time;
    s->txns[i].end_time = -1;
    s->txns[i].wait_start = -1;
    return i;
}

int get_or_create_resource(Simulator *s, const char *id)
{
    int i = find_resource(s, id);
    if (i >= 0) {
        return i;
    }
    if (s->n_resources >= MAX_RESOURCE) {
        fprintf(stderr, "Too many resources\n");
        exit(1);
    }

    i = s->n_resources++;
    memset(&s->resources[i], 0, sizeof(s->resources[i]));
    copy_name(s->resources[i].id, id);
    return i;
}

int load_events(Simulator *s, const char *csv_path)
{
    FILE *f = fopen(csv_path, "r");
    if (!f) {
        perror("fopen dataset");
        return -1;
    }

    char line[256];
    int count = 0;

    while (fgets(line, sizeof(line), f)) {
        char fields[5][MAX_NAME] = {{0}};
        line[strcspn(line, "\r\n")] = '\0';
        trim(line);

        if (line[0] == '\0' || strncmp(line, "time,", 5) == 0) {
            continue;
        }
        if (split_csv(line, fields, 5) < 5) {
            continue;
        }
        if (count >= MAX_EVENTS) {
            fprintf(stderr, "Too many events\n");
            break;
        }

        Event *ev = &s->events[count];
        memset(ev, 0, sizeof(*ev));
        ev->time = atoi(fields[0]);
        copy_name(ev->txn_id, fields[1]);
        copy_name(ev->resource_id, fields[3]);
        ev->lock_type = LOCK_X;

        if (strcmp(fields[2], "lock") == 0) {
            ev->action = ACTION_LOCK;
        } else if (strcmp(fields[2], "unlock") == 0) {
            ev->action = ACTION_UNLOCK;
        } else if (strcmp(fields[2], "commit") == 0) {
            ev->action = ACTION_COMMIT;
        } else {
            continue;
        }

        get_or_create_txn(s, ev->txn_id, ev->time);
        if (strcmp(ev->resource_id, "-") != 0 && ev->resource_id[0] != '\0') {
            get_or_create_resource(s, ev->resource_id);
        }
        count++;
    }

    fclose(f);
    s->n_events = count;
    fprintf(s->log, "Loaded %d events from %s\n", count, csv_path);
    fprintf(s->log, "Transactions: %d, resources: %d\n\n", s->n_txns, s->n_resources);
    return count;
}
