#include "ncbp/log.h"
#include <stdarg.h>
#include <time.h>
#include <string.h>

static enum ncbp_log_level g_level = NCBP_LOG_INFO;
static const char *level_names[] = { "DEBUG", "INFO", "WARN", "ERROR" };

void ncbp_log_set_level(enum ncbp_log_level level)
{
    g_level = level;
}

void ncbp_log_write(enum ncbp_log_level level, const char *fmt, ...)
{
    if (level < g_level)
        return;

    time_t now = time(NULL);
    struct tm tm;
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif

    char timebuf[32];
    strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", &tm);

    fprintf(stderr, "%s [%s] ", timebuf, level_names[level]);

    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);

    fputc('\n', stderr);
    fflush(stderr);
}
