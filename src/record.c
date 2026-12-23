#include "agent.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static void write_risk(cJSON *o, Risk v) {
    cJSON_AddNumberToObject(o, "low", v.wet);
    cJSON_AddNumberToObject(o, "high", v.upper);
    cJSON_AddNumberToObject(o, "conflict", v.conflict);
    cJSON_AddNumberToObject(o, "missing", v.missing);
    cJSON_AddNumberToObject(o, "sensitive", v.sensitive);
    cJSON_AddNumberToObject(o, "decision", v.decision);
    cJSON_AddNumberToObject(o, "cycle", v.seconds);
}
char *serialize(const Run *r, const char *mode) {
    cJSON *j = cJSON_CreateObject();
    cJSON_AddStringToObject(j, "mode", mode);
    cJSON_AddNumberToObject(j, "time", (double)r->obs.ts);
    cJSON_AddNumberToObject(j, "cm", r->obs.high);
    cJSON_AddNumberToObject(j, "lag", r->obs.offset);
    cJSON_AddStringToObject(j, "source", r->tide_status);
    cJSON_AddNumberToObject(j, "past", (double)r->past);
    cJSON_AddNumberToObject(j, "pastWet", r->past_wet);
    cJSON_AddNumberToObject(j, "pastCm", r->past_high);
    cJSON_AddNumberToObject(j, "pastDecision", r->past_decision);
    cJSON_AddNumberToObject(j, "failures", r->failures);
    cJSON_AddNumberToObject(j, "proposal", r->advice);
    cJSON_AddNumberToObject(j, "action", action(r->final.decision));
    cJSON_AddNumberToObject(j, "photo", photo_record(r->obs.ts));
    cJSON_AddNumberToObject(j, "db", drainage_ready());
    cJSON_AddStringToObject(j, "feedback", r->feedback);
    cJSON_AddStringToObject(j, "note", r->note);
    write_risk(j, r->final);
    cJSON *a = cJSON_AddArrayToObject(j, "steps");
    for (int i = 0; i < r->count; i++) {
        Step s = r->steps[i];
        cJSON *o = cJSON_CreateObject();
        cJSON_AddItemToArray(a, o);
        cJSON_AddNumberToObject(o, "k", s.gauge);
        cJSON_AddNumberToObject(o, "station", gauges[s.gauge]);
        cJSON_AddNumberToObject(o, "rain", s.value);
        cJSON_AddNumberToObject(o, "planner", s.planner);
        cJSON_AddStringToObject(o, "why", s.why);
        write_risk(o, s.after);
    }
    char *json = cJSON_PrintUnformatted(j);
    cJSON_Delete(j);
    return json;
}
static int log_line(const char *file, const char *text) {
    FILE *f = fopen(file, "ab");
    if (!f)
        return 0;
    int ok = fprintf(f, "%s\n", text) > 0;
    return fclose(f) == 0 && ok;
}
static Stamp clock_kst(int delay);
int feedback(Stamp t, int outcome) {
    if (!check_goal(t) || !accept_outcome(outcome))
        return 0;
    char s[90];
    snprintf(s, sizeof s, "%lld,%d,%lld", t, outcome, clock_kst(0));
    return log_line("results/feedback.csv", s);
}
void last_feedback(Run *r) {
    FILE *f = fopen("results/feedback.csv", "rb");
    if (!f)
        return;
    char s[90];
    Stamp t;
    int a;
    while (fgets(s, sizeof s, f))
        if (sscanf(s, "%lld,%d", &t, &a) == 2 && check_goal(t) && t < r->obs.ts &&
            accept_outcome(a))
            snprintf(r->feedback, sizeof r->feedback, "%lld=%d", t, a);
    fclose(f);
}
Stamp now_kst(void) {
    return clock_kst(120);
}
static Stamp clock_kst(int delay) {
    /* Select the KST minute two minutes back for AWS reporting latency. */
    time_t t = time(NULL) + 9 * 3600 - delay;
    struct tm *z = gmtime(&t);
    if (!z)
        return 0;
    return (1900LL + z->tm_year) * 100000000LL + (z->tm_mon + 1) * 1000000LL +
           z->tm_mday * 10000 + z->tm_hour * 100 + z->tm_min;
}
static int available(const char *name) {
    const char *v = getenv(name);
    return v && *v;
}
int live_once(Tools *tools, char **json, int *seconds, Stamp *id) {
    if (!available("KMA_AUTH_KEY") || !available("KHOA_SERVICE_KEY") ||
        !available("OPENAI_API_KEY"))
        return 0;
    static Memory m;
    static History past;
    if (past.n == 0) {
        Dataset data;
        Memory recent = {0};
        if (!load_data(&data))
            return 0;
        for (int i = 0; i < data.n; i++)
            if (abs(data.frames[i].offset) <= 60) {
                Run old;
                if (!run_agent(&old, &data.frames[i], &recent, &past, NULL, 0))
                    return 0;
            }
    }
    if (past.n == 128) {
        memmove(past.rows, past.rows + 1, 127 * sizeof(Run));
        past.n--;
    }
    Frame current = {.ts = now_kst(), .high = MISSING};
    Run r;
    if (!run_agent(&r, &current, &m, &past, tools, 0))
        return 0;
    *json = serialize(&r, "live");
    if (!*json || !log_line("results/live.jsonl", *json)) {
        free(*json);
        *json = NULL;
        return 0;
    }
    *seconds = r.final.seconds;
    *id = current.ts;
    return 1;
}
static void order_of(const Run *r, char order[5]) {
    for (int k = 0; k < r->count; k++)
        order[k] = 'A' + r->steps[k].gauge;
    order[r->count] = 0;
}
int replay(int export_json) {
    Dataset data;
    static History past;
    Memory m = {0}, base = {0};
    past.n = 0;
    if (!load_data(&data)) {
        fprintf(stderr, "Missing or invalid data. Run from the project root.\n");
        return 1;
    }
    FILE *f = export_json ? stdout : fopen("results/compare.csv", "wb");
    if (!f)
        return 1;
    if (export_json)
        fprintf(f, "[");
    else
        fprintf(f, "kst,forecast_cm,lag_min,full_reads,agent_reads,order,lower,upper,missing,"
                   "conflict,full_action,agent_action,cycle_sec\n");
    int n = 0, total = 0, same = 0, counts[4] = {0}, hist[5] = {0};
    for (int i = 0; i < data.n; i++) {
        Frame *v = &data.frames[i];
        Run a, b;
        if (abs(v->offset) > 60)
            continue;
        if (!run_agent(&a, v, &m, &past, NULL, 0) || !run_agent(&b, v, &base, NULL, NULL, 1))
            return 1;
        if (export_json) {
            char *s = serialize(&a, "replay");
            if (!s)
                return 1;
            fprintf(f, "%s%s\n", n ? "," : "", s);
            free(s);
        } else {
            char order[5];
            order_of(&a, order);
            fprintf(f, "%lld,%d,%d,4,%d,%s,%d,%d,%d,%d,%d,%d,%d\n", v->ts, v->high, v->offset,
                    a.count, order, a.final.wet, a.final.upper, a.final.missing,
                    a.final.conflict, b.final.decision, a.final.decision, a.final.seconds);
        }
        n++;
        total += a.count;
        hist[a.count]++;
        same += a.final.decision == b.final.decision;
        counts[a.final.decision]++;
    }
    if (export_json) {
        Frame demo[] = {{202408230645LL, 930, -21, {5, -1, 0, -1}},
                        {202408230645LL, 967, -21, {-2, 0, 0, 0}},
                        {202408230645LL, 867, -21, {0, 0, 0, 0}},
                        {202408230645LL, -1, 0, {-1, -1, -1, -1}}};
        for (int i = 0; i < 4; i++) {
            Run r;
            Memory clean = {0};
            if (!run_agent(&r, demo + i, &clean, NULL, NULL, 0))
                return 1;
            strcpy(r.tide_status, "synthetic");
            char *s = serialize(&r, "simulation");
            if (!s)
                return 1;
            printf(",%s\n", s);
            free(s);
        }
        puts("]");
    } else {
        if (fclose(f) != 0)
            return 1;
        printf("Replay: %d eligible, %d outside. Full=%d adaptive=%d saved=%.2f%% "
               "agreement=%d/%d\n",
               n, data.n - n, 4 * n, total, 100 * (1 - total / (4.0 * n)), same, n);
        printf("Actions: priority=%d verify=%d monitor=%d. Reads: 2=%d 3=%d 4=%d\n", counts[2],
               counts[1], counts[0], hist[2], hist[3], hist[4]);
    }
    return n == 76 ? 0 : 1;
}
