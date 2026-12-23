/*
 * Supplementary tests for the Sorae coastal flood monitoring agent, v4.0.
 * Run in the v4.0 repository root as described in REVIEW.md.
 * Does not contact external services, alter inputs or write to the repository.
 */
#include "agent.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *labels[] = {"monitor", "verify", "priority", "outside"};
static void check(int value, const char *msg) {
    if (!value) {
        fprintf(stderr, "%s\n", msg);
        exit(EXIT_FAILURE);
    }
}
static void order(const Run *r, char s[5]) {
    for (int k = 0; k < r->count; ++k)
        s[k] = (char)('A' + r->steps[k].gauge);
    s[r->count] = 0;
}

static void compare_memory(void) {
    Dataset data;
    Memory prior = {0};
    static History cases[2];
    int n = 0, changed = 0, countdiff = 0, actiondiff = 0, fullmatch = 0;
    int reads[3] = {0};
    check(load_data(&data), "Run from v4.0 root with the original data folder.");
    puts("kst,history_order,reset_order,order_changed,history_reads,reset_reads,"
         "full_reads,history_advice,reset_advice,full_advice,history_next_seconds");
    for (int i = 0; i < data.n; ++i) {
        const Frame *f = &data.frames[i];
        if (abs(f->offset) > 60)
            continue;
        Memory reset = {0}, all = {0};
        Run a, b, c;
        check(run_agent(&a, f, &prior, &cases[0], NULL, 0), "History run failed");
        check(run_agent(&b, f, &reset, &cases[1], NULL, 0), "Reset run failed");
        check(run_agent(&c, f, &all, NULL, NULL, 1), "Full run failed");
        char ao[5], bo[5];
        order(&a, ao);
        order(&b, bo);
        int swapped = strcmp(ao, bo) != 0;
        ++n;
        changed += swapped;
        countdiff += a.count != b.count;
        actiondiff += a.final.decision != b.final.decision;
        fullmatch += a.final.decision == c.final.decision;
        reads[0] += a.count;
        reads[1] += b.count;
        reads[2] += c.count;
        printf("%lld,%s,%s,%d,%d,%d,%d,%s,%s,%s,%d\n", f->ts, ao, bo, swapped,
               a.count, b.count, c.count, labels[a.final.decision],
               labels[b.final.decision], labels[c.final.decision], a.final.seconds);
    }
    fprintf(stderr, "Observed timestamps: %d\nHistory vs reset: %d different orders, "
            "%d different read counts, %d different decisions.\n"
            "Total reads (history/reset/full): %d/%d/%d\n"
            "History vs full decision agreement: %d/%d\n",
            n, changed, countdiff, actiondiff, reads[0], reads[1], reads[2], fullmatch, n);
}
static void compare_synthetic(void) {
    const int levels[] = {MISSING, 880, 905, 906, 907, 951, 952, 953, 954, 967};
    const int rain[] = {CONFLICT, MISSING, 0, 4, 5, 80};
    int matrix[4][4] = {{0}}, n = 0, diff = 0, fewer = 0;
    for (size_t i = 0; i < sizeof levels / sizeof levels[0]; ++i) {
        for (int j = 0; j < 6*6*6*6; ++j) {
            Frame f = {.ts = 202408230645LL, .high = levels[i], .offset = -21};
            for (int k = 0, x = j; k < 4; ++k, x /= 6)
                f.rain[k] = rain[x % 6];
            Run early, full;
            Memory separate[2] = {0};
            check(run_agent(&early, &f, &separate[0], NULL, NULL, 0), "Early run failed");
            check(run_agent(&full, &f, &separate[1], NULL, NULL, 1), "Full run failed");
            ++matrix[full.final.decision][early.final.decision];
            diff += full.final.decision != early.final.decision;
            fewer += full.final.conflict > early.final.conflict;
            ++n;
        }
    }
    puts("full_advice,early_monitor,early_verify,early_priority,early_outside");
    for (int i = 0; i < 4; ++i)
        printf("%s,%d,%d,%d,%d\n", labels[i], matrix[i][0], matrix[i][1],
               matrix[i][2], matrix[i][3]);
    fprintf(stderr, "Synthetic inputs: %d, decision differences: %d, "
            "fewer conflicts observed by early stopping: %d\n", n, diff, fewer);
}
int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "memory") == 0) compare_memory();
    else if (argc == 2 && strcmp(argv[1], "synthetic") == 0) compare_synthetic();
    else {
        fputs("Usage: check_sorae memory | synthetic\n", stderr);
        return EXIT_FAILURE;
    }
    return ferror(stdout) ? EXIT_FAILURE : EXIT_SUCCESS;
}
