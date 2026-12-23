#include "agent.h"
#include "cJSON.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CAP 262144
/* The desktop application processes one request at a time. */
static char buffer[CAP];
static cJSON *get(const cJSON *j, const char *name) {
    return cJSON_GetObjectItemCaseSensitive(j, name);
}
static const char *string(const cJSON *j, const char *name) {
    return cJSON_GetStringValue(get(j, name));
}
static cJSON *parse(const char *s) {
    if (!s || strstr(s, "\\u0000"))
        return NULL;
    return cJSON_ParseWithOpts(s, NULL, 1);
}
static int url_key(const char *name, char out[1300]) {
    const char *s = getenv(name);
    int n = 0;
    if (!s || !*s || strlen(s) > 400)
        return 0;
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (isalnum(c) || strchr("-_.~", c))
            out[n++] = (char)c;
        else
            n += sprintf(out + n, "%%%02X", c);
    }
    out[n] = 0;
    return 1;
}
int read_rain(char *text, Stamp ts, int id) {
    int found = UNREAD;
    for (char *s = strtok(text, "\r\n"); s; s = strtok(NULL, "\r\n")) {
        while (isspace((unsigned char)*s))
            s++;
        if (!isdigit((unsigned char)*s))
            continue;
        Stamp tm;
        int st;
        double r;
        /* KMA AWS2: KST, STN, WD1, WS1, WDS, WSS, WD10, WS10, TA, RF, RN15, RN60. */
        int n = sscanf(s, "%lld %d %*s %*s %*s %*s %*s %*s %*s %*s %*s %lf", &tm, &st, &r);
        if (n != 3 || tm != ts || st != id)
            continue;
        int x = (!isfinite(r) || r < 0 || r > 1000) ? MISSING : (int)lround(r * 10);
        found = merge_rain(found, x);
    }
    return found == UNREAD ? MISSING : found;
}
int fetch_rain(Stamp ts, int gauge, Tools *tools) {
    char path[1700], key[1300];
    if (!url_key("KMA_AUTH_KEY", key))
        return MISSING;
    snprintf(path, sizeof path,
             "/api/typ01/cgi-bin/url/nph-aws2_min?tm2=%lld&stn=%d&disp=0&help=2&authKey=%s", ts,
             gauge, key);
    if (!tools->query("apihub.kma.go.kr", path, NULL, NULL, buffer, CAP))
        return MISSING;
    return read_rain(buffer, ts, gauge);
}
static int number(cJSON *v) {
    char *end = NULL;
    double x = cJSON_IsNumber(v)   ? v->valuedouble
               : cJSON_IsString(v) ? strtod(v->valuestring, &end)
                                   : -1;
    if (end && (*end || end == v->valuestring))
        return -1;
    return isfinite(x) && x >= 0 && x <= 2000 && floor(x) == x ? (int)x : -1;
}
static int minute(cJSON *v, Stamp ts) {
    const char *p = cJSON_GetStringValue(v);
    if (!p)
        return -1;
    char digits[16] = {0};
    int n = 0;
    for (; *p; p++) {
        if (isdigit((unsigned char)*p)) {
            if (n >= 14)
                return -1;
            digits[n++] = *p;
        } else if (!strchr("T-: /. ", *p))
            return -1;
    }
    if (n != 12 && n != 14)
        return -1;
    digits[12] = 0;
    Stamp t = strtoll(digits, NULL, 10);
    if (!check_goal(t) || t / 10000 != ts / 10000)
        return -1;
    return (int)(t / 100 % 100 * 60 + t % 100);
}
int read_tide(const char *json, Frame *obs) {
    cJSON *root = parse(json), *r = get(root, "response");
    if (!r)
        r = root;
    cJSON *list = get(get(r, "body"), "items");
    if (get(list, "item"))
        list = get(list, "item");
    if (!list)
        list = get(r, "items");
    int best = 3000, cm = -1, lag = 0, bad = 0;
    const char *code = string(get(r, "header"), "resultCode");
    if (code && strcmp(code, "00") && strcmp(code, "0000") && strcmp(code, "0"))
        bad = 1;
    cJSON *j;
    for (j = cJSON_IsArray(list) ? list->child : list; j; j = j->next) {
        const char *station = string(j, "obsCode");
        if (station && strcmp(station, "DT_0001"))
            continue;
        int m = minute(get(j, "predcDt"), obs->ts);
        int kind = number(get(j, "extrSe"));
        int x = number(get(j, "predcTdlvVl"));
        if (m < 0 || x < 0 || (kind != 1 && kind != 3))
            continue;
        int delta = (int)(obs->ts / 100 % 100 * 60 + obs->ts % 100) - m;
        if (abs(delta) == best && cm != x && lag == delta)
            bad = 1;
        if (abs(delta) < best || (abs(delta) == best && delta < lag)) {
            best = abs(delta);
            cm = x;
            lag = delta;
        }
    }
    cJSON_Delete(root);
    if (bad || cm < 0)
        return 0;
    obs->high = cm;
    obs->offset = lag;
    return 1;
}
int fetch_tide(Run *r, Tools *tools) {
    char path[1700], key[1300];
    r->obs.high = MISSING;
    r->obs.offset = 0;
    if (!url_key("KHOA_SERVICE_KEY", key)) {
        strcpy(r->tide_status, "no-key");
        return 0;
    }
    snprintf(path, sizeof path,
             "/1192136/tideFcstHghLw/"
             "GetTideFcstHghLwApiService?serviceKey=%s&type=json&obsCode=DT_0001&reqDate=%lld&"
             "pageNo=1&numOfRows=10",
             key, r->obs.ts / 10000);
    if (!tools->query("apis.data.go.kr", path, NULL, NULL, buffer, CAP)) {
        strcpy(r->tide_status, "http-error");
        return 0;
    }
    int ok = read_tide(buffer, &r->obs);
    strcpy(r->tide_status, ok ? "KHOA" : "schema-or-data-error");
    return ok;
}
int parse_choice(const char *data, int mask, char why[200]) {
    cJSON *root = parse(data), *a = get(root, "choices"), *choice = cJSON_GetArrayItem(a, 0);
    cJSON *msg = get(choice, "message"), *ref = get(msg, "refusal");
    const char *finish = string(choice, "finish_reason");
    cJSON *item = parse(string(msg, "content"));
    const char *pick = string(item, "action"), *explain = string(item, "evidence");
    int idx = -1;
    if (cJSON_IsArray(a) && cJSON_GetArraySize(a) == 1 && finish && !strcmp(finish, "stop") &&
        (!ref || cJSON_IsNull(ref)) && cJSON_IsObject(item) && cJSON_GetArraySize(item) == 2 &&
        pick && strlen(pick) == 1 && explain && *explain && strlen(explain) < 200 &&
        !strpbrk(explain, "\n\r<>")) {
        const char *set = mask ? "ABCD" : "MHP";
        const char *p = strchr(set, *pick);
        if (p && (!mask || (mask & (1 << (p - set))))) {
            idx = (int)(p - set);
            strcpy(why, explain);
        }
    }
    cJSON_Delete(item);
    cJSON_Delete(root);
    return idx;
}
int model(Run *r, Tools *tools, int remaining, char why[200]) {
    const char *key = getenv("OPENAI_API_KEY"), *name = getenv("OPENAI_MODEL");
    if (!key || !*key)
        return -1;
    if (!name || !*name)
        name = "gpt-4.1-mini";
    const char *sys = remaining
                          ? "Choose one unused AWS gauge. Seek independent corroboration. "
                            "A=Siheung B=Songdo C=Sinhyeon D=Yeonsu."
                          : "Suggest M monitoring, H human review, P priority human review. "
                            "Within +/-60 min P if high>=953 or high>=906 and two gauges each "
                            ">=5 tenths. Review uncertainty. No dispatch.";
    char state[650];
    Frame *v = &r->obs;
    snprintf(state, sizeof state,
             "KST %lld, forecast cm=%d, offset minutes=%d, 60min rain in tenths mm A=%d B=%d "
             "C=%d D=%d. -3 unread -2 conflict -1 missing. Earlier case %lld high=%d wet=%d. "
             "Feedback code=%s (1 water 2 dry 3 unknown). Give a short factual evidence "
             "summary in Korean under 45 characters. Never invent observations.",
             v->ts, v->high, v->offset, v->rain[0], v->rain[1], v->rain[2], v->rain[3], r->past,
             r->past_high, r->past_wet, r->feedback);
    cJSON *q = cJSON_CreateObject();
    cJSON_AddStringToObject(q, "model", name);
    cJSON_AddBoolToObject(q, "store", 0);
    cJSON_AddNumberToObject(q, "max_completion_tokens", 400);
    cJSON *messages = cJSON_AddArrayToObject(q, "messages");
    for (int i = 0; i < 2; i++) {
        cJSON *m = cJSON_CreateObject();
        cJSON_AddItemToArray(messages, m);
        cJSON_AddStringToObject(m, "role", i ? "user" : "system");
        cJSON_AddStringToObject(m, "content", i ? state : sys);
    }
    cJSON *format = cJSON_AddObjectToObject(q, "response_format");
    cJSON_AddStringToObject(format, "type", "json_schema");
    cJSON *j = cJSON_AddObjectToObject(format, "json_schema");
    cJSON_AddStringToObject(j, "name", "sorae_review");
    cJSON_AddBoolToObject(j, "strict", 1);
    cJSON *s = cJSON_AddObjectToObject(j, "schema");
    cJSON_AddStringToObject(s, "type", "object");
    cJSON_AddBoolToObject(s, "additionalProperties", 0);
    cJSON *props = cJSON_AddObjectToObject(s, "properties"),
          *required = cJSON_AddArrayToObject(s, "required");
    const char *keys[] = {"action", "evidence"};
    for (int i = 0; i < 2; i++) {
        cJSON_AddItemToArray(required, cJSON_CreateString(keys[i]));
        cJSON_AddStringToObject(cJSON_AddObjectToObject(props, keys[i]), "type", "string");
    }
    cJSON *options = cJSON_AddArrayToObject(get(props, "action"), "enum");
    for (int i = 0; i < (remaining ? 4 : 3); i++)
        if (!remaining || (remaining & (1 << i))) {
            char label[] = {(remaining ? "ABCD" : "MHP")[i], 0};
            cJSON_AddItemToArray(options, cJSON_CreateString(label));
        }
    char *body = cJSON_PrintUnformatted(q);
    cJSON_Delete(q);
    if (!body)
        return -1;
    int ok = tools->query("api.openai.com", "/v1/chat/completions", body, key, buffer, CAP);
    free(body);
    return ok ? parse_choice(buffer, remaining, why) : -1;
}
