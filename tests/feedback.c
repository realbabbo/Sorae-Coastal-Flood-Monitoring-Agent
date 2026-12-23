#include "agent.h"
#include <stdio.h>
#include <string.h>
/* Run only in a temporary working directory created by integration.sh. */
int main(void) {
    Run r = {.obs.ts = 202408230646LL};
    if (feedback(202408230645LL, 0) || feedback(202408230645LL, 4))
        return 1;
    if (!feedback(202408230645LL, 2) || !feedback(202408230647LL, 1))
        return 2;
    last_feedback(&r);
    if (strcmp(r.feedback, "202408230645=2"))
        return 3;
    puts("PASS isolated feedback write, outcome validation, earlier-only read");
    return 0;
}
