#ifndef SORAE_AGENT_H
#define SORAE_AGENT_H
/* Times are twelve digit KST. Rain fields are in tenths of a mm per 60 min. */
enum {
    UNREAD = -3,
    CONFLICT = -2,
    MISSING = -1,
    MONITOR = 0,
    VERIFY = 1,
    PRIORITY = 2,
    OUTSIDE = 3
};
typedef long long Stamp;
typedef struct {
    Stamp ts;
    int high, offset, rain[4];
} Frame;
typedef struct {
    int wet, upper, missing, conflict, count, sensitive, decision, seconds;
} Risk;
typedef struct {
    int gauge, value, planner;
    char why[200];
    Risk after;
} Step;
typedef struct {
    Frame obs;
    int count, previous, advice, failures, read_all;
    Stamp past;
    int past_high, past_wet, past_decision;
    Step steps[4];
    Risk final;
    char note[200], tide_status[96], feedback[32];
} Run;
typedef struct {
    Stamp t[4];
    int value[4];
} Memory;
typedef struct {
    Frame frames[128];
    int n;
} Dataset;
typedef struct {
    Run rows[128];
    int n;
} History;
typedef struct {
    int online;
    int (*query)(const char *, const char *, const char *, const char *, char *, int);
} Tools;
extern const int gauges[4];
int merge_rain(int a, int b);
int needs_more(int low, int high, int attempts);
int trigger(int high, int wet);
int enforce(int high, int offset, int lower, int upper, int missing, int conflict, int advice);
int interval(int decision);
int action(int decision);
int choose(int mask, int recent, int invalid);
int photo_record(Stamp t);
int drainage_ready(void);
int accept_outcome(int n);
int age_minutes(Stamp now, Stamp other);
Risk evaluate(const Frame *frame, int proposal);
int load_data(Dataset *set);
int run_agent(Run *out, const Frame *input, Memory *memory, History *history, Tools *tools,
              int all);
int check_goal(Stamp ts);
void recall(Run *r, const History *h);
int acquire(Run *r, int k, const Frame *input, Tools *tools);
int plan(Run *r, Memory *m, Tools *tools, Step *step);
int read_rain(char *text, Stamp ts, int id);
int read_tide(const char *json, Frame *obs);
int fetch_tide(Run *r, Tools *tools);
int fetch_rain(Stamp ts, int gauge, Tools *tools);
int model(Run *r, Tools *tools, int remaining, char why[200]);
int parse_choice(const char *data, int mask, char why[200]);
int https(const char *, const char *, const char *, const char *, char *, int);
char *serialize(const Run *r, const char *mode);
void last_feedback(Run *r);
int feedback(Stamp t, int outcome);
int live_once(Tools *tools, char **json, int *seconds, Stamp *id);
int serve(Tools *tools);
int replay(int export_json);
Stamp now_kst(void);
#endif
