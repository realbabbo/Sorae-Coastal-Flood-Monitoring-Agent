#include "agent.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int load_table(Dataset *s, int extra) {
    FILE *f = fopen(extra ? "data/minute.csv" : "data/replay.csv", "rb");
    if (!f)
        return 0;
    char line[1200];
    int rows = 0;
    if (!fgets(line, sizeof line, f)) {
        fclose(f);
        return 0;
    }
    while (fgets(line, sizeof line, f)) {
        Stamp ts;
        int minute, r[4];
        int n = sscanf(
            line, extra ? "%lld,%d,%d,%d,%d,%d" : "%lld,%*d,%d,%*d,%*d,%*d,%*d,%d,%d,%d,%d",
            &ts, &minute, r, r + 1, r + 2, r + 3);
        if (n != 6 || !check_goal(ts) || ts / 10000 < 20240822 || ts / 10000 > 20240823 ||
            minute != (ts / 100 % 100) * 60 + ts % 100) {
            fclose(f);
            return 0;
        }
        int i = 0;
        while (i < s->n && s->frames[i].ts < ts)
            i++;
        if (i == s->n || s->frames[i].ts != ts) {
            if (s->n >= 128) {
                fclose(f);
                return 0;
            }
            memmove(s->frames + i + 1, s->frames + i, (s->n - i) * sizeof(Frame));
            s->n++;
            s->frames[i] = (Frame){ts, MISSING, minute, {UNREAD, UNREAD, UNREAD, UNREAD}};
        }
        for (int k = 0; k < 4; k++) {
            if (r[k] < -1 || r[k] > 10000) {
                fclose(f);
                return 0;
            }
            int *p = &s->frames[i].rain[k];
            *p = merge_rain(*p, r[k]);
        }
        rows++;
    }
    fclose(f);
    return rows == (extra ? 44 : 40);
}
int load_data(Dataset *s) {
    memset(s, 0, sizeof *s);
    if (!load_table(s, 0) || !load_table(s, 1) || s->n != 79)
        return 0;
    FILE *f = fopen("data/forecast.csv", "rb");
    if (!f)
        return 0;
    char buf[500];
    int d, h, m, cm;
    while (fgets(buf, sizeof buf, f)) {
        if (sscanf(buf, "2024-08-%d,%d:%d,%d", &d, &h, &m, &cm) != 4)
            continue;
        if (h < 0 || h >= 24 || m < 0 || m >= 60 || cm < 0 || cm > 2000) {
            fclose(f);
            return 0;
        }
        for (int i = 0; i < s->n; i++) {
            Frame *v = s->frames + i;
            if (v->ts / 10000 % 100 != d)
                continue;
            if (v->high != MISSING) {
                fclose(f);
                return 0;
            }
            v->high = cm;
            v->offset -= h * 60 + m;
        }
    }
    fclose(f);
    for (int i = 0; i < s->n; i++)
        if (s->frames[i].high < 0)
            return 0;
    return 1;
}
