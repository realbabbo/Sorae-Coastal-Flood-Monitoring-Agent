/* Slides 11 and 20. Two equal positive rain values, followed by a conflicting reading.
   The first two 5s mean 0.5 mm. The input is synthetic, not the 06:45 archive. */
#include "agent.h"
#include <stdio.h>
int main(void) {
    Frame frame = {.ts = 202408230645LL, .high = 952, .offset = -21,
                   .rain = {5, 5, CONFLICT, 0}};
    Memory memory[2] = {0};
    Run runs[2];
    for (int all = 0; all <= 1; ++all) {
        if (!run_agent(&runs[all], &frame, &memory[all], NULL, NULL, all))
            return 1;
        printf("%s reads=%d decision=%s conflicts=%d\n",
               all ? "Full" : "Early", runs[all].count,
               runs[all].final.decision == PRIORITY ? "priority" :
               runs[all].final.decision == VERIFY ? "verify" : "other",
               runs[all].final.conflict);
    }
    return !(runs[0].count == 2 && runs[0].final.decision == PRIORITY &&
             runs[0].final.conflict == 0 && runs[1].count == 4 &&
             runs[1].final.decision == VERIFY && runs[1].final.conflict == 1);
}
