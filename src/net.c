/* Three fixed TLS hosts only. No credential-bearing redirect, URL or body in logs. */
#include "agent.h"
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <curl/curl.h>
typedef struct {
    char *p;
    size_t cap, used;
} Buffer;
static size_t append(char *p, size_t n, size_t m, void *arg) {
    Buffer *b = arg;
    if (!n || m > (b->cap - b->used - 1) / n)
        return 0;
    memcpy(b->p + b->used, p, n * m);
    b->used += n * m;
    b->p[b->used] = 0;
    return n * m;
}
#else
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#endif
int https(const char *host, const char *path, const char *payload, const char *key, char *out,
          int cap) {
    if (!host || !path || cap < 2 || strlen(path) > 1800 || *path != '/' ||
        strpbrk(path, "\r\n ") ||
        (strcmp(host, "api.openai.com") && strcmp(host, "apis.data.go.kr") &&
         strcmp(host, "apihub.kma.go.kr")))
        return 0;
    char auth[1200] = "";
    if (key) {
        if (!payload || strcmp(host, "api.openai.com") || strlen(key) > 1024 ||
            strpbrk(key, "\r\n "))
            return 0;
        snprintf(auth, sizeof auth, "Authorization: Bearer %s", key);
    }
    out[0] = 0;
#ifndef _WIN32
    char url[2048];
    snprintf(url, sizeof url, "https://%s%s", host, path);
    CURL *h = curl_easy_init();
    if (!h)
        return 0;
    Buffer b = {out, (size_t)cap, 0};
    struct curl_slist *headers = NULL;
    if (payload) {
        headers = curl_slist_append(NULL, "Content-Type: application/json");
        headers = curl_slist_append(headers, auth);
        curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(h, CURLOPT_POSTFIELDS, payload);
    }
    curl_easy_setopt(h, CURLOPT_URL, url);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, append);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &b);
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 6L);
    curl_easy_setopt(h, CURLOPT_TIMEOUT, payload ? 24L : 12L);
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 0L);
    CURLcode rc = curl_easy_perform(h);
    long code = 0;
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &code);
    curl_slist_free_all(headers);
    curl_easy_cleanup(h);
    return rc == CURLE_OK && code == 200 && b.used && b.used == strlen(out);
#else
    wchar_t whost[96], wpath[2000], headers[1400] = L"";
    if (!MultiByteToWideChar(CP_UTF8, 0, host, -1, whost, 96) ||
        !MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, 2000))
        return 0;
    if (payload) {
        wcscpy(headers, L"Content-Type: application/json\r\n");
        if (!MultiByteToWideChar(CP_UTF8, 0, auth, -1, headers + wcslen(headers), 1250))
            return 0;
        wcscat(headers, L"\r\n");
    }
    HINTERNET h = WinHttpOpen(L"Sorae/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (!h)
        return 0;
    WinHttpSetTimeouts(h, 6000, 6000, 12000, payload ? 24000 : 12000);
    HINTERNET c = WinHttpConnect(h, whost, 443, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, payload ? L"POST" : L"GET", wpath, NULL, NULL, NULL,
                                         WINHTTP_FLAG_SECURE)
                    : NULL;
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER, code = 0, len = sizeof code, used = 0,
          size = payload ? (DWORD)strlen(payload) : 0;
    if (r && WinHttpSetOption(r, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof policy) &&
        WinHttpSendRequest(r, headers, (DWORD)-1, (void *)payload, size, size, 0) &&
        WinHttpReceiveResponse(r, NULL) &&
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL,
                            &code, &len, NULL)) {
        for (;;) {
            DWORD n = 0;
            if (used >= (DWORD)cap - 1 || !WinHttpReadData(r, out + used, cap - 1 - used, &n)) {
                code = 0;
                break;
            }
            if (!n)
                break;
            used += n;
        }
    }
    out[used] = 0;
    SecureZeroMemory(headers, sizeof headers);
    if (r)
        WinHttpCloseHandle(r);
    if (c)
        WinHttpCloseHandle(c);
    WinHttpCloseHandle(h);
    return code == 200 && used && strlen(out) == used;
#endif
}
