/* Recreate the case sequence and verify the numerical claims in the v4.0 paper.
   This is an offline check. No outcome from a later frame is passed to the agent. */
#include "agent.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(condition) do { if (!(condition)) { \
    fprintf(stderr, "Study check failed at line %d: %s\n", __LINE__, #condition); \
    return EXIT_FAILURE; } } while (0)
static const char *sites[] = {"시흥", "송도", "신현동", "인천연수"};
static const char *actions[] = {"관찰 유지", "재확인", "우선점검", "감시 제외"};
static History history;
int main(void) {
    Dataset ds;
    Memory mem = {0};
    int days[2][5] = {{0}}, nr[5]={0}, match=0, outside=0, shown=0;
    const Stamp key[] = {202408220648LL, 202408230610LL, 202408230611LL,
                         202408230644LL, 202408230645LL};
    const char *orders[]={"ABC", "ABCD", "BACD", "BACD", "BA"};
    const int expect[]={PRIORITY, VERIFY, VERIFY, VERIFY, PRIORITY};
    REQUIRE(load_data(&ds) && ds.n==79);
    for (int i=0;i<ds.n;++i) {
        Frame *f=&ds.frames[i];
        if (abs(f->offset)>60) { ++outside; continue; }
        Run a,b;
        Memory empty={0};
        REQUIRE(run_agent(&a,f,&mem,&history,NULL,0));
        REQUIRE(run_agent(&b,f,&empty,NULL,NULL,1));
        REQUIRE(b.count==4 && a.count>=2 && a.count<=4);
        REQUIRE(a.final.decision==b.final.decision);
        ++nr[a.count]; ++match;
        int *d=days[f->ts/10000==20240823];
        ++d[0]; d[1]+=a.count; ++d[2+a.final.decision];
        if (shown<5 && key[shown]==f->ts) {
            printf("%lld  %d cm  ",f->ts,f->high);
            char order[5]={0};
            for(int k=0;k<a.count;++k) {
                Step *s=&a.steps[k];
                order[k]=(char)('A'+s->gauge);
                REQUIRE(s->value>=0);
                printf("%s%s %.1f mm",k?" / ":"",sites[s->gauge],s->value/10.0);
            }
            printf("  -> %s (%d s)\n",actions[a.final.decision],a.final.seconds);
            REQUIRE(!strcmp(order,orders[shown]) && a.final.decision==expect[shown]);
            if (shown==3 || shown==4) {
                REQUIRE(a.obs.high==952 && a.obs.rain[1]==5);
                REQUIRE(a.obs.rain[0]==(shown==3?0:5));
                REQUIRE(a.final.seconds==(shown==3?180:60));
                REQUIRE(a.steps[0].after.wet==1 && a.steps[0].after.upper==4);
                if(shown==4) REQUIRE(a.obs.rain[2]==UNREAD && a.obs.rain[3]==UNREAD);
            }
            ++shown;
        }
    }
    REQUIRE(shown==5 && outside==3 && match==76);
    REQUIRE(nr[2]==17 && nr[3]==24 && nr[4]==35);
    int truth[2][5]={{20,60,0,0,20},{56,186,0,39,17}};
    for (int d=0;d<2;d++) {
        for (int j=0;j<5;j++) REQUIRE(days[d][j]==truth[d][j]);
        printf("08-%02d frames=%d full=%d read=%d monitor=%d verify=%d priority=%d\n",
          d+22,days[d][0],4*days[d][0],days[d][1],days[d][2],days[d][3],days[d][4]);
    }
    REQUIRE(trigger(905,2)==0 && trigger(906,2)==1 && trigger(906,1)==0);
    REQUIRE(trigger(952,1)==0 && trigger(953,0)==1);
    REQUIRE(enforce(952,-21,2,4,0,1,MONITOR)==VERIFY);
    REQUIRE(enforce(952,-21,2,4,0,0,MONITOR)==PRIORITY);
    REQUIRE(enforce(953,61,0,1,0,0,MONITOR)==OUTSIDE);
    REQUIRE(enforce(953,-60,0,1,0,0,MONITOR)==PRIORITY);
    REQUIRE(enforce(952,-22,1,1,0,0,MONITOR)==VERIFY);
    REQUIRE(enforce(951,-22,1,1,0,0,MONITOR)==MONITOR);
    int reads=days[0][1]+days[1][1];
    printf("PASS %d/%d agreement. %d -> %d, saved %d (%.2f%%).\n",
           match,match,4*match,reads,4*match-reads,100.0*(4*match-reads)/(4*match));
    return EXIT_SUCCESS;
}
