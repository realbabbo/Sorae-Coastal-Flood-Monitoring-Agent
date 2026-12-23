#include "agent.h"
#include "cJSON.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int count;
#define CHECK(x)                                                                               \
    do {                                                                                       \
        if (!(x)) {                                                                            \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x);                               \
            exit(1);                                                                           \
        }                                                                                      \
        count++;                                                                               \
    } while (0)
static int mock_calls, fault;
static const char *fixture =
    "{\"response\":{\"header\":{\"resultCode\":\"00\"},\"body\":{\"items\":{\"item\":[{"
    "\"obsCode\":\"DT_0001\",\"predcDt\":\"2024-08-23 "
    "01:06:00\",\"extrSe\":\"2\",\"predcTdlvVl\":100},{\"obsCode\":\"DT_0001\",\"predcDt\":"
    "\"2024-08-23 07:06:00\",\"extrSe\":\"1\",\"predcTdlvVl\":\"952\"}]}}}}";
static int mock(const char *host, const char *path, const char *body, const char *key,
                char *out, int cap) {
    if (fault == 1)
        return 0;
    if (!strcmp(host, "apis.data.go.kr")) {
        CHECK(strstr(path, "reqDate=20240823") && strstr(path, "DT_0001") && !key && !body);
        snprintf(out, cap, "%s", fixture);
        return 1;
    }
    if (!strcmp(host, "apihub.kma.go.kr")) {
        int st = 0;
        CHECK(sscanf(strstr(path, "&stn="), "&stn=%d", &st) == 1 && !key && !body);
        snprintf(out, cap, "202408230645 %d 0 0 0 0 0 0 20 1 0 0.5 0", st);
        return 1;
    }
    CHECK(!strcmp(host, "api.openai.com") && key && body && strstr(body, "json_schema") &&
          !strstr(body, "unit-key"));
    if (fault == 2) {
        strcpy(out, "{}");
        return 1;
    }
    const char *picks = "BAM";
    int idx = mock_calls++;
    if (idx >= 3)
        return 0;
    snprintf(out, cap,
             "{\"choices\":[{\"message\":{\"content\":\"{\\\"action\\\":\\\"%c\\\","
             "\\\"evidence\\\":\\\"%s\\\"}\"},\"finish_reason\":\"stop\"}]}",
             picks[idx],
             idx == 0   ? "송도의 강수량을 먼저 확인합니다."
             : idx == 1 ? "시흥 관측값으로 교차 확인합니다."
                        : "모의 응답에서 관찰 유지를 제안했습니다.");
    return 1;
}
static void test_api(void) {
    Frame f = {.ts = 202408230645LL, .high = MISSING};
    char lines[] = "#header\n202408230645 565 0 0 0 0 0 0 0 0 0 0.5\n202408230645 565 0 0 0 0 "
                   "0 0 0 0 0 0.0\n";
    CHECK(read_rain(lines, f.ts, 565) == CONFLICT);
    char old[] = "202408230644 565 0 0 0 0 0 0 0 0 0 0.5";
    CHECK(read_rain(old, f.ts, 565) == MISSING);
    CHECK(read_tide(fixture, &f) && f.high == 952 && f.offset == -21);
    f.ts = 202408220645LL;
    CHECK(!read_tide(fixture, &f));
    f.ts = 202408230645LL;
    CHECK(!read_tide("bad", &f));
    char why[200] = {0};
    CHECK(parse_choice("{\"choices\":[]}", 0, why) < 0);
    const char *bad = "{\"choices\":[{\"message\":{\"content\":\"{\\\"action\\\":\\\"A\\\","
                      "\\\"evidence\\\":\\\"ok\\\"}\"},\"finish_reason\":\"stop\"}]}";
    CHECK(parse_choice(bad, 2, why) < 0);
    CHECK(parse_choice(bad, 1, why) == 0);
    Tools t = {1, mock};
    Memory m = {0};
    Run r;
    CHECK(run_agent(&r, &f, &m, NULL, &t, 0) && mock_calls == 3 && r.advice == MONITOR &&
          r.final.decision == PRIORITY && r.steps[0].gauge == 1 && r.steps[1].gauge == 0);
    char *json = serialize(&r, "mock");
    CHECK(json && !strstr(json, "unit-key"));
    FILE *out = tmpfile(); /* The complete mock logs belong to the scenario test. */
    CHECK(out != NULL);
    fprintf(out, "%s\n", json);
    fclose(out);
    free(json);
    fault = 1;
    CHECK(run_agent(&r, &f, &m, NULL, &t, 0) && r.final.decision == VERIFY &&
          r.final.missing == 4 && r.failures == 1);
    fault = 2;
    CHECK(run_agent(&r, &f, &m, NULL, &t, 0) && r.final.decision == PRIORITY &&
          r.failures == 1);
    printf("PASS API: station/time, duplicates, schema, invalid response, outage, fallback, "
           "safety override, 3 mock model decisions\n");
}
static void fixed_orders(Dataset *s) {
    FILE *f = fopen("results/orders.csv", "wb");
    CHECK(f != NULL);
    fputs("order,reads,agreement\n", f);
    int min = 10000, max = 0, equal = 0, less = 0;
    for (int t = 0; t < 256; t++) {
        int o[4], mask = 0, total = 0, agree = 0;
        for (int k = 0; k < 4; k++) {
            o[k] = t >> (2 * k) & 3;
            mask |= 1 << o[k];
        }
        if (mask != 15)
            continue;
        for (int i = 0; i < s->n; i++) {
            Frame v = s->frames[i];
            if (abs(v.offset) > 60)
                continue;
            Risk ref = evaluate(&v, 0);
            for (int j = 0; j < 4; j++)
                v.rain[j] = UNREAD;
            Risk risk = evaluate(&v, 0);
            for (int k = 0; k < 4 && needs_more(risk.wet, risk.upper, k); k++) {
                v.rain[o[k]] = s->frames[i].rain[o[k]];
                total++;
                risk = evaluate(&v, 0);
            }
            agree += ref.decision == risk.decision;
        }
        fprintf(f, "%c%c%c%c,%d,%d\n", 65 + o[0], 65 + o[1], 65 + o[2], 65 + o[3], total,
                agree);
        if (total < min)
            min = total;
        if (total > max)
            max = total;
        less += total < 246;
        equal += total == 246;
    }
    fclose(f);
    printf("Fixed early-stop permutations 24: min=%d max=%d lessThan246=%d equal246=%d\n", min,
           max, less, equal);
}
int main(void) {
    CHECK(check_goal(202402290005LL) && !check_goal(202502290005LL) &&
          !check_goal(202413010100LL));
    CHECK(!check_goal(202408220060LL) && !check_goal(202408222400LL));
    Frame one = {.ts = 202408230645LL};
    CHECK(read_tide("{\"body\":{\"items\":{\"item\":{\"predcDt\":\"2024-08-23 "
                    "07:06:00\",\"extrSe\":1,\"predcTdlvVl\":952}}}}",
                    &one) &&
          one.high == 952);

    Dataset s;
    CHECK(load_data(&s) && s.n == 79);
    CHECK(merge_rain(0, 0) == 0 && merge_rain(0, 5) == CONFLICT &&
          merge_rain(MISSING, 5) == CONFLICT);
    CHECK(enforce(953, -60, 0, 1, 0, 0, 0) == PRIORITY);
    CHECK(enforce(952, 60, 1, 1, 0, 0, 0) == VERIFY);
    CHECK(enforce(905, 0, 2, 2, 0, 0, 0) == VERIFY);
    CHECK(enforce(950, 61, 4, 4, 0, 0, 0) == OUTSIDE);
    CHECK(enforce(967, 0, 0, 4, 0, 1, 0) == VERIFY);
    CHECK(enforce(880, 5, 0, 0, 0, 0, 0) == MONITOR &&
          enforce(880, 5, 0, 0, 0, 0, 2) == VERIFY);
    CHECK(interval(MONITOR) == 600 && interval(VERIFY) == 180 && interval(PRIORITY) == 60 &&
          interval(OUTSIDE) == 900);
    CHECK(accept_outcome(1) && !accept_outcome(0) && !accept_outcome(4) && !drainage_ready());
    CHECK(photo_record(202408230713LL) == 23 && photo_record(202408220648LL) == 22);
    int hs[] = {-1, 880, 905, 906, 907, 951, 952, 953, 954, 967};
    int values[] = {CONFLICT, MISSING, 0, 4, 5, 80};
    int different = 0, n = 0, hidden = 0;
    for (int t = 0; t < 1296; t++)
        for (int k = 0; k < 10; k++) {
            Frame v = {.ts = 202408230645LL, .high = hs[k], .offset = -21};
            for (int q = t, i = 0; i < 4; i++, q /= 6)
                v.rain[i] = values[q % 6];
            Run r, b;
            Memory m = {0};
            CHECK(run_agent(&r, &v, &m, NULL, NULL, 0) && run_agent(&b, &v, &m, NULL, NULL, 1));
            CHECK(r.count >= 2 && r.count <= 4 && r.final.wet <= b.final.wet &&
                  r.final.upper >= b.final.upper);
            if (!b.final.conflict && !b.final.missing)
                CHECK(r.final.decision == b.final.decision);
            if (r.final.conflict)
                CHECK(r.final.decision == VERIFY);
            different += r.final.decision != b.final.decision;
            hidden += b.final.conflict > r.final.conflict;
            n++;
        }
    printf("PASS synthetic factorial: %d combinations, action differences=%d, fewer conflicts "
           "observed=%d\n",
           n, different, hidden);
    fixed_orders(&s);
    test_api();
    printf("PASS %d checks. No external service calls.\n", count);
    return 0;
}
