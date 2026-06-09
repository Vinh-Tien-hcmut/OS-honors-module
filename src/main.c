#include "deadlock.h"

static void usage(const char *prog)
{
    fprintf(stderr,
        "Usage: %s <dataset.csv> [log_file] [metrics_csv]\n",
        prog);
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        usage(argv[0]);
        return 1;
    }

    const char *csv_path = argv[1];
    const char *log_path = argc >= 3 ? argv[2] : "simulation.log";
    const char *metrics_path = argc >= 4 ? argv[3] : "metrics.csv";

    Simulator sim;
    sim_init(&sim, log_path);

    if (load_events(&sim, csv_path) <= 0) {
        fprintf(stderr, "Could not load dataset: %s\n", csv_path);
        sim_close(&sim);
        return 1;
    }

    printf("2PL database deadlock simulator\n");
    printf("Dataset: %s\n", csv_path);
    printf("Log: %s\n", log_path);

    run_simulation(&sim);
    print_metrics(&sim);
    save_metrics_csv(&sim, metrics_path);
    sim_close(&sim);

    printf("Metrics: %s\n", metrics_path);
    return 0;
}
