#ifndef NCBP_LOG_H
#define NCBP_LOG_H

#include <stdio.h>

enum ncbp_log_level {
    NCBP_LOG_DEBUG = 0,
    NCBP_LOG_INFO  = 1,
    NCBP_LOG_WARN  = 2,
    NCBP_LOG_ERROR = 3,
};

void ncbp_log_set_level(enum ncbp_log_level level);
void ncbp_log_write(enum ncbp_log_level level, const char *fmt, ...)
#ifndef _MSC_VER
    __attribute__((format(printf, 2, 3)))
#endif
    ;

#define NCBP_DEBUG(...) ncbp_log_write(NCBP_LOG_DEBUG, __VA_ARGS__)
#define NCBP_INFO(...)  ncbp_log_write(NCBP_LOG_INFO,  __VA_ARGS__)
#define NCBP_WARN(...)  ncbp_log_write(NCBP_LOG_WARN,  __VA_ARGS__)
#define NCBP_ERROR(...) ncbp_log_write(NCBP_LOG_ERROR, __VA_ARGS__)

#endif
