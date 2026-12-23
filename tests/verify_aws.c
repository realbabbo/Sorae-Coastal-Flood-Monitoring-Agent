/* Offline extraction of RN60 from raw KMA public minute tables. The HTML
   column walk is adapted from the project v0.3 agent/kma.c. */
#include "agent.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char page[2097152];
static int single(const char *p, const char *end) {
    for (int j = 0; j < 5; j++) {
        p = strstr(p, "</td>");
        if (!p || p >= end)
            return -2;
        p = strstr(p + 5, "<td");
        if (!p || p >= end)
            return -2;
        p = strchr(p, '>');
        if (!p || p >= end)
            return -2;
        p++;
    }
    const char *q = strstr(p, "</td>");
    if (!q || q > end || q - p >= 32)
        return -2;
    char s[32] = {0};
    memcpy(s, p, (size_t)(q - p));
    char *e;
    double v = strtod(s, &e);
    if (e == s)
        return -1;
    while (*e && isspace((unsigned char)*e))
        e++;
    if (*e || !isfinite(v) || v < 0 || v > 1000 || fabs(v * 10 - round(v * 10)) > 0.00001)
        return -2;
    return (int)round(v * 10);
}
static int extract(int st) {
    char needle[48];
    snprintf(needle, sizeof needle, "stn_select(%d);", st);
    const char *p = page;
    int x = UNREAD;
    while ((p = strstr(p, needle))) {
        const char *e = strstr(p, "</tr>");
        if (!e)
            return CONFLICT;
        int v = single(p, e);
        x = merge_rain(x, v);
        p = e + 5;
    }
    return x;
}
int main(int argc, char **argv) {
    Dataset data;
    if (argc != 2 || !load_data(&data))
        return 2;
    /* The public edition ships the extracted fields rather than the original pages. */
    if (strcmp(argv[1], "--reference") == 0) {
        FILE *ref = fopen("results/kma_check.csv", "rb");
        char line[512], extra;
        if (!ref || !fgets(line, sizeof line, ref)) return 5;
        int missing = 0;
        if (data.n != 79) return 6;
        for (int i = 0; i < data.n; ++i) {
            long long stamp;
            int rain[4], n;
            if (!fgets(line, sizeof line, ref) ||
                sscanf(line, "%lld,%d,%d,%d,%d,%d %c", &stamp,
                       &rain[0], &rain[1], &rain[2], &rain[3], &n, &extra) != 6 ||
                stamp != data.frames[i].ts || n != 4) return 7;
            for (int k=0; k<4; ++k) {
                if (rain[k] != data.frames[i].rain[k] || rain[k] < MISSING) return 8;
                missing += rain[k] == MISSING;
            }
        }
        if (fgets(line, sizeof line, ref) || ferror(ref) || missing != 23) return 9;
        fclose(ref);
        printf("PASS RN60 reference CSV: %d times, %d/%d fields, missing=%d. Original pages in course ZIP.\n",
               data.n, data.n*4, data.n*4, missing);
        return 0;
    }
    int good = 0, miss = 0;
    puts("kst,siheung_565,songdo_631,sinhyeon_367,yeonsu_512,matching_fields");
    for (int i = 0; i < data.n; i++) {
        Frame r = data.frames[i];
        char path[1000], stamp[40];
        Stamp t = r.ts;
        snprintf(path, sizeof path, "%s/%lld.html", argv[1], t);
        FILE *f = fopen(path, "rb");
        if (!f)
            return 3;
        size_t size = fread(page, 1, sizeof page - 1, f);
        page[size] = 0;
        fclose(f);
        snprintf(stamp, sizeof stamp, "%04d.%02d.%02d.%02d:%02d", (int)(t / 100000000),
                 (int)(t / 1000000 % 100), (int)(t / 10000 % 100), (int)(t / 100 % 100),
                 (int)(t % 100));
        if (!strstr(page, stamp))
            return 4;
        int ok = 0;
        printf("%lld", t);
        for (int k = 0; k < 4; k++) {
            int result = extract(gauges[k]);
            printf(",%d", result);
            if (result == r.rain[k] && result >= MISSING)
                ok++;
            miss += result == MISSING;
        }
        good += ok;
        printf(",%d\n", ok);
    }
    fprintf(stderr, "KMA tables: %d, matching RN60 fields: %d/%d (including missing=%d)\n",
            data.n, good, 4 * data.n, miss);
    return good == 4 * data.n ? 0 : 1;
}
