#include "ncbp/clipboard.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef __ANDROID__
char *ncbp_clipboard_get(void) { return NULL; }
int ncbp_clipboard_set(const char *text, size_t len) { (void)text; (void)len; return -1; }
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
