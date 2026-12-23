/* Freestanding C11. The same translation unit is compiled for native and WebAssembly. */
#include "agent.h"

int merge_rain(int a, int b) {
    if (a == CONFLICT || b == CONFLICT)
        return CONFLICT;
    if (a == UNREAD)
        return b;
    if (a == b)
        return a;
    /* Also withhold a valid/missing duplicate. Never guess which record wins. */
    return CONFLICT;
}
int trigger(int high, int wet) {
    return high >= 953 || (high >= 906 && wet >= 2);
}
int needs_more(int low, int high, int attempts) {
    /* Stop only when a two-gauge quorum can no longer change. */
    return attempts < 4 && low < 2 && high >= 2;
}
int enforce(int high, int offset, int lower, int upper, int missing, int conflict, int advice) {
    if (high < 0 || conflict)
        return VERIFY;
    if (offset < -60 || offset > 60)
        return OUTSIDE;
    if (trigger(high, lower))
        return PRIORITY;
    if (missing || trigger(high, upper) || trigger(high + 1, upper) || lower >= 2)
        return VERIFY;
    /* An optional model can request a review but cannot issue a priority order. */
    return advice == MONITOR ? MONITOR : VERIFY;
}
int interval(int decision) {
    return decision == PRIORITY  ? 60
           : decision == VERIFY  ? 180
           : decision == MONITOR ? 600
                                 : 900;
}
int action(int decision) {
    /* A closed action set, no actuation or public messages. */
    switch (decision) {
    case PRIORITY:
        return 2; /* 담당자에게 통로 상태와 배수 여건의 우선 확인 요청 */
    case VERIFY:
        return 1; /* 자료 검증 및 현장 확인 요청 */
    case OUTSIDE:
        return 3; /* 고조 감시창 밖. 일반 감시는 별도로 유지 */
    default:
        return 0; /* 관측 유지 */
    }
}
int choose(int mask, int recent, int invalid) {
    /* Prefer a recently wet site. Break ties by a stable site order. */
    int pool = mask & recent;
    if (!pool)
        pool = mask & ~invalid;
    if (!pool)
        pool = mask;
    for (int k = 0; k < 4; k++)
        if (pool & (1 << k))
            return k;
    return -1;
}
int photo_record(Stamp t) {
    /* Archive lookup only, unavailable as a sensor. */
    if (t == 202408220558LL || t == 202408220648LL || t == 202408221554LL)
        return 22;
    if (t == 202408230713LL)
        return 23;
    return 0;
}
int drainage_ready(void) {
    /* No calibrated terrain/drainage DB in this release. */
    return 0;
}
int accept_outcome(int n) {
    /* 1: water observed; 2: no water observed; 3: unable to confirm. */
    return n >= 1 && n <= 3;
}
