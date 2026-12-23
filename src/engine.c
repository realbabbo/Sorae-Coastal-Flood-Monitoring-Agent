#include "agent.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
const int gauges[4] = {565, 631, 367, 512};

int check_goal(Stamp ts) {
    /* One coastal site, one timestamp, one human review recommendation. */
    if (ts < 200001010000LL || ts >= 210001010000LL)
        return 0;
    int month = (int)(ts / 1000000 % 100);
    int day = (int)(ts / 10000 % 100);
    int hour = (int)(ts / 100 % 100), minute = (int)(ts % 100);
    if (month < 1 || month > 12 || day < 1 || hour >= 24 || minute >= 60)
        return 0;
    const int days[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int leap = (month == 2 && ts / 100000000 % 4 == 0);
    return day <= days[month] + leap;
}
int age_minutes(Stamp now, Stamp other) {
    if (now / 10000 != other / 10000 || other >= now)
        return -1;
    return (int)((now / 100 % 100 - other / 100 % 100) * 60 + now % 100 - other % 100);
}
Risk evaluate(const Frame *frame, int proposal) {
    Risk v = {.upper = 4};
    for (int i = 0; i < 4; i++) {
        int x = frame->rain[i];
        if (x == UNREAD)
            continue;
        v.count++;
        if (x == CONFLICT)
            v.conflict++;
        else if (x < 0)
            v.missing++;
        else if (x >= 5)
            v.wet++;
        else
            v.upper--;
    }
    int h = frame->high;
    v.sensitive = h >= 0 && (trigger(h - 1, v.wet) != trigger(h + 1, v.wet) ||
                             trigger(h - 1, v.upper) != trigger(h + 1, v.upper));
    v.decision = enforce(h, frame->offset, v.wet, v.upper, v.missing, v.conflict, proposal);
    v.seconds = interval(v.decision);
    return v;
}
void recall(Run *r, const History *h) {
    /* Select the closest earlier record; latest wins exact ties. */
    int best = 1000000;
    for (int i = 0; h && i < h->n; i++) {
        const Run *p = &h->rows[i];
        if (p->obs.ts >= r->obs.ts || p->obs.high < 0 || p->final.conflict)
            continue;
        int distance = abs(p->obs.high - r->obs.high) + abs(p->obs.offset - r->obs.offset) +
                       5 * abs(p->final.wet - r->final.wet);
        if (distance <= best) {
            best = distance;
            r->past = p->obs.ts;
            r->past_high = p->obs.high;
            r->past_wet = p->final.wet;
            r->past_decision = p->final.decision;
        }
    }
}
int plan(Run *r, Memory *m, Tools *tools, Step *step) {
    int mask = 0, wet = 0, bad = 0;
    for (int k = 0; k < 4; k++) {
        if (r->obs.rain[k] == UNREAD)
            mask |= 1 << k;
        int delta = age_minutes(r->obs.ts, m->t[k]);
        if (delta > 0 && delta <= 15) {
            if (m->value[k] >= 5)
                wet |= 1 << k;
            if (m->value[k] < 0)
                bad |= 1 << k;
        }
    }
    if (!mask)
        return -1;
    if (tools && tools->online && !r->failures) {
        int picked = model(r, tools, mask, step->why);
        if (picked >= 0 && picked < 4 && (mask & (1 << picked))) {
            step->planner = 1;
            return picked;
        }
        r->failures++;
    }
    step->planner = r->failures ? -1 : 0;
    int k = choose(mask, wet, bad);
    snprintf(step->why, sizeof step->why, "%s",
             (wet & (1 << k)) ? "최근 15분 안에 강수가 확인된 지점을 다시 조회합니다."
                              : "아직 조회하지 않은 지점에서 강수 조건을 확인합니다.");
    return k;
}
int acquire(Run *r, int k, const Frame *input, Tools *tools) {
    if (k < 0 || k > 3 || r->obs.rain[k] != UNREAD)
        return CONFLICT;
    int x = tools && tools->online ? fetch_rain(r->obs.ts, gauges[k], tools) : input->rain[k];
    if (x < CONFLICT || x > 10000)
        x = MISSING;
    r->obs.rain[k] = x;
    return x;
}
int run_agent(Run *r, const Frame *input, Memory *m, History *hist, Tools *tools, int all) {
    if (!check_goal(input->ts))
        return 0;
    memset(r, 0, sizeof *r);
    r->obs.ts = input->ts;
    r->obs.high = input->high;
    r->obs.offset = input->offset;
    r->read_all = all;
    r->advice = MONITOR;
    for (int i = 0; i < 4; i++)
        r->obs.rain[i] = UNREAD;
    if (tools && tools->online) {
        last_feedback(r);
        fetch_tide(r, tools);
    } else
        strcpy(r->tide_status, "archive");
    Risk v = evaluate(&r->obs, MONITOR);
    recall(r, hist);
    while (r->count < 4 && (all || needs_more(v.wet, v.upper, r->count))) {
        Step *s = &r->steps[r->count];
        int k = all ? r->count : plan(r, m, tools, s);
        if (k < 0 || k > 3 || r->obs.rain[k] != UNREAD)
            return 0;
        s->gauge = k;
        s->value = acquire(r, k, input, tools);
        m->t[k] = input->ts;
        m->value[k] = s->value;
        s->after = v = evaluate(&r->obs, MONITOR);
        r->count++;
    }
    r->final = v;
    recall(r, hist);
    if (tools && tools->online) {
        int proposal = r->failures ? -1 : model(r, tools, 0, r->note);
        if (proposal < 0) {
            if (!r->failures)
                r->failures++;
            strcpy(
                r->note,
                "LLM 호출 실패 또는 응답 거부. 판단 우선순위를 적용하고 담당자 확인을 요청합니다.");
            r->advice = VERIFY;
        } else
            r->advice = proposal;
    } else
        strcpy(r->note, "저장 자료 재생. 외부 LLM 호출 없이 판단 우선순위를 적용했습니다.");
    r->final = evaluate(&r->obs, r->advice);
    if (hist && hist->n < 128)
        hist->rows[hist->n++] = *r;
    return 1;
}
