/* Test-only substitutes for the clock and the three remote hosts.
 * Link instead of net.c and use --wrap=time. Run only in a temporary directory.
 * The production CLI, server, controller, request builders and parsers are unchanged. */
#include "agent.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static int round_id, picks;

time_t __wrap_time(time_t *dst) {
    /* First observation 06:45 KST. Feedback arrives at 06:48. Next query 06:49. */
    static int calls;
    time_t t = 1724363220 + (calls == 0 ? 0 : calls == 1 ? 60 : 240);
    calls++;
    if (dst)
        *dst = t;
    return t;
}

int https(const char *host, const char *path, const char *body, const char *key,
          char *out, int cap) {
    assert(cap > 1024);
    if (!strcmp(host, "apis.data.go.kr")) {
        assert(!key && !body && strstr(path, "reqDate=20240823"));
        if (++round_id > 1)
            return 0;
        strcpy(out, "{\"response\":{\"header\":{\"resultCode\":\"00\"},"
                    "\"body\":{\"items\":{\"item\":[{\"obsCode\":\"DT_0001\","
                    "\"predcDt\":\"2024-08-23 07:06:00\",\"extrSe\":1,"
                    "\"predcTdlvVl\":952}]}}}}");
        return 1;
    }
    if (!strcmp(host, "apihub.kma.go.kr")) {
        if (round_id != 1)
            return 0;
        int id = 0;
        assert(!body && !key && strstr(path, "tm2=202408230645"));
        assert(sscanf(strstr(path, "&stn="), "&stn=%d", &id) == 1);
        assert((picks == 1 && id == 631) || (picks == 2 && id == 565));
        snprintf(out, cap, "202408230645 %d 0 0 0 0 0 0 20 1 0 0.5 0", id);
        return 1;
    }
    assert(!strcmp(host, "api.openai.com") && !strcmp(path, "/v1/chat/completions"));
    assert(body && key && !strcmp(key, "fixture-secret") && !strstr(body, key));
    if (round_id != 1) {
        assert(strstr(body, "202408230645=1"));
        return 0;
    }
    assert(picks < 3);
    snprintf(out, cap,
             "{\"choices\":[{\"message\":{\"content\":\"{\\\"action\\\":\\\"%c\\\","
             "\\\"evidence\\\":\\\"모의 응답\\\"}\"},\"finish_reason\":\"stop\"}]}",
             "BAM"[picks++]);
    return 1;
}
