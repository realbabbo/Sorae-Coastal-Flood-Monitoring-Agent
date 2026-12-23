#include "agent.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif
int main(int argc, char **argv) {
    Tools tools = {1, https};
    if (argc == 1 || !strcmp(argv[1], "--compare"))
        return replay(0);
    if (!strcmp(argv[1], "--export"))
        return replay(1);
    if (!strcmp(argv[1], "--serve"))
        return serve(&tools);
    if (!strcmp(argv[1], "--live") || !strcmp(argv[1], "--watch")) {
        do {
            char *out = NULL;
            int wait;
            Stamp t;
            if (!live_once(&tools, &out, &wait, &t)) {
                fputs("LIVE stopped: check KMA_AUTH_KEY, KHOA_SERVICE_KEY, OPENAI_API_KEY, "
                      "data and results directories.\n",
                      stderr);
                return 2;
            }
            puts(out);
            free(out);
            fflush(stdout);
            if (!strcmp(argv[1], "--live"))
                break;
#ifdef _WIN32
            Sleep((DWORD)wait * 1000);
#else
            sleep((unsigned)wait);
#endif
        } while (1);
        return 0;
    }
    fprintf(stderr, "sorae --compare | --export | --serve | --live | --watch\n");
    return 2;
}
