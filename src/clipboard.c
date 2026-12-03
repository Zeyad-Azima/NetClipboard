#include "ncbp/clipboard.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif

#ifdef __ANDROID__
char *ncbp_clipboard_get(void) { return NULL; }
int ncbp_clipboard_set(const char *text, size_t len) { (void)text; (void)len; return -1; }

#elif defined(_WIN32)

#include <windows.h>

char *ncbp_clipboard_get(void)
{
    if (!OpenClipboard(NULL))
        return NULL;

    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (!h) {
        CloseClipboard();
        return NULL;
    }

    wchar_t *wide = (wchar_t *)GlobalLock(h);
    if (!wide) {
        CloseClipboard();
        return NULL;
    }

    int utf8_len = WideCharToMultiByte(CP_UTF8, 0, wide, -1, NULL, 0, NULL, NULL);
    if (utf8_len <= 0) {
        GlobalUnlock(h);
        CloseClipboard();
        return NULL;
    }

    char *utf8 = malloc((size_t)utf8_len);
    if (!utf8) {
        GlobalUnlock(h);
        CloseClipboard();
        return NULL;
    }

    WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8, utf8_len, NULL, NULL);
    GlobalUnlock(h);
    CloseClipboard();
    return utf8;
}

int ncbp_clipboard_set(const char *text, size_t len)
{
    int wide_len = MultiByteToWideChar(CP_UTF8, 0, text, (int)len, NULL, 0);
    if (wide_len <= 0)
        return -1;

    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)(wide_len + 1) * sizeof(wchar_t));
    if (!hMem)
        return -1;

    wchar_t *wide = (wchar_t *)GlobalLock(hMem);
    if (!wide) {
        GlobalFree(hMem);
        return -1;
    }

    MultiByteToWideChar(CP_UTF8, 0, text, (int)len, wide, wide_len);
    wide[wide_len] = L'\0';
    GlobalUnlock(hMem);

    if (!OpenClipboard(NULL)) {
        GlobalFree(hMem);
        return -1;
    }

    EmptyClipboard();
    if (!SetClipboardData(CF_UNICODETEXT, hMem)) {
        CloseClipboard();
        GlobalFree(hMem);
        return -1;
    }

    CloseClipboard();
    return 0;
}

#else

static int run_cmd_read(const char *cmd, char **out)
{
    FILE *fp = popen(cmd, "r");
    if (!fp) return -1;

    size_t cap = 4096, len = 0;
    char *buf = malloc(cap);
    if (!buf) { pclose(fp); return -1; }

    size_t n;
    while ((n = fread(buf + len, 1, cap - len - 1, fp)) > 0) {
        len += n;
        if (len >= cap - 1) {
            cap *= 2;
            char *tmp = realloc(buf, cap);
            if (!tmp) { free(buf); pclose(fp); return -1; }
            buf = tmp;
        }
    }
    buf[len] = '\0';
    pclose(fp);
    *out = buf;
    return 0;
}

static int cmd_exists(const char *cmd)
{
    char check[512];
    snprintf(check, sizeof(check), "which %s >/dev/null 2>&1", cmd);
    return system(check) == 0;
}

char *ncbp_clipboard_get(void)
{
    char *result = NULL;

    if (cmd_exists("xclip")) {
        if (run_cmd_read("xclip -selection clipboard -o 2>/dev/null", &result) == 0)
            return result;
    }
    if (cmd_exists("xsel")) {
        if (run_cmd_read("xsel --clipboard --output 2>/dev/null", &result) == 0)
            return result;
    }
    if (cmd_exists("wl-paste")) {
        if (run_cmd_read("wl-paste --no-newline 2>/dev/null", &result) == 0)
            return result;
    }
#ifdef __APPLE__
    if (run_cmd_read("pbpaste 2>/dev/null", &result) == 0)
        return result;
#endif
    return NULL;
}

int ncbp_clipboard_set(const char *text, size_t len)
{
    FILE *fp = NULL;

    if (cmd_exists("xclip")) {
        fp = popen("xclip -selection clipboard 2>/dev/null", "w");
    } else if (cmd_exists("xsel")) {
        fp = popen("xsel --clipboard --input 2>/dev/null", "w");
    } else if (cmd_exists("wl-copy")) {
        fp = popen("wl-copy 2>/dev/null", "w");
    }
#ifdef __APPLE__
    if (!fp)
        fp = popen("pbcopy 2>/dev/null", "w");
#endif

    if (!fp) return -1;
    fwrite(text, 1, len, fp);
    int status = pclose(fp);
    return status == 0 ? 0 : -1;
}

#endif /* !__ANDROID__ */
