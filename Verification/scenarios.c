/* Presentation pp. 16-17. Link only to tests/live_mock.c and its virtual clock.
 * Run in an isolated directory populated with the experiment inputs. */
#include "agent.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MUST(x) do { if (!(x)) { fprintf(stderr, "Scenario check failed at line %d\n", __LINE__); exit(1); } } while (0)
static int number(cJSON *j, const char *field) {
    cJSON *x=cJSON_GetObjectItemCaseSensitive(j,field);
    MUST(cJSON_IsNumber(x));
    return x->valueint;
}
static void save(cJSON *j, const char *path) {
    /* Identify both replays as simulations, never as actual API responses. */
    MUST(cJSON_ReplaceItemInObjectCaseSensitive(j,"mode",cJSON_CreateString("mock")));
    char *s=cJSON_PrintUnformatted(j);
    MUST(s != NULL);
    FILE *fp=fopen(path,"wb");
    MUST(fp && fprintf(fp,"%s\n",s)>0 && !fclose(fp));
    free(s);
    cJSON_Delete(j);
}
int main(void) {
    Tools tools={1,https};
    int sec=0;
    Stamp t=0;
    char *s=NULL;
    MUST(live_once(&tools,&s,&sec,&t));
    cJSON *j=cJSON_Parse(s);
    free(s);
    MUST(j && t==202408230645LL && sec==60 && number(j,"cm")==952);
    cJSON *a=cJSON_GetObjectItemCaseSensitive(j,"steps");
    MUST(cJSON_GetArraySize(a)==2 && number(cJSON_GetArrayItem(a,0),"station")==631);
    MUST(number(cJSON_GetArrayItem(a,1),"station")==565);
    for(int i=0;i<2;i++) MUST(number(cJSON_GetArrayItem(a,i),"rain")==5);
    MUST(number(j,"proposal")==MONITOR && number(j,"decision")==PRIORITY);
    save(j,"results/mock.json");
    MUST(feedback(t,1));
    FILE *fp=fopen("results/feedback.csv","rb");
    char rec[100];
    MUST(fp && fgets(rec,sizeof rec,fp) && !fclose(fp));
    MUST(!strcmp(rec,"202408230645,1,202408230648\n"));
    puts("PASS p16 mock: 06:45 advice monitor, decision priority, 60 s. Feedback at 06:48.");
    MUST(live_once(&tools,&s,&sec,&t));
    j=cJSON_Parse(s);
    free(s);
    MUST(j && t==202408230649LL && sec==180 && number(j,"cm")==MISSING);
    MUST(number(j,"missing")==4 && number(j,"decision")==VERIFY && number(j,"failures")==1);
    a=cJSON_GetObjectItemCaseSensitive(j,"steps");
    MUST(cJSON_GetArraySize(a)==4);
    for(int i=0;i<4;i++) MUST(number(cJSON_GetArrayItem(a,i),"rain")==MISSING);
    const char *f=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(j,"feedback"));
    MUST(f && strcmp(f,"202408230645=1")==0);
    save(j,"results/outage.json");
    puts("PASS p17 mock: 06:49 feedback in request, missing tide and 4 rainfall readings, verify, 180 s.");
    return 0;
}
