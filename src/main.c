#include "deadlock.h"

static void print_usage(const char *program)
{
    fprintf(stderr,
            "Usage: %s <dataset.csv> [log_file] [metrics_csv] [priority_config.csv]\n",
            program);
}

int main(int argc, char *argv[])
{
    Simulator simulator;
    FILE *log_file = NULL;
    const char *metrics_path = NULL;

    if (argc < 2 || argc > 5) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    sim_init(&simulator);

    if (load_transactions(&simulator, argv[1]) != 0) {
        return EXIT_FAILURE;
    }

    if (argc >= 5 && load_priorities(&simulator, argv[4]) != 0) {
        return EXIT_FAILURE;
    }

    if (argc >= 3) {
        log_file = fopen(argv[2], "w");
        if (log_file == NULL) {
            fprintf(stderr, "Error: cannot open log file '%s'.\n", argv[2]);
            return EXIT_FAILURE;
        }
        simulation_set_log(log_file);
    }

    run_simulation(&simulator);
    print_metrics(&simulator);

    if (argc >= 4) {
        metrics_path = argv[3];
        save_metrics_csv(&simulator, metrics_path);
    }

    if (log_file != NULL) {
        fclose(log_file);
    }

    return EXIT_SUCCESS;
}
