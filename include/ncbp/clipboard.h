#ifndef NCBP_CLIPBOARD_H
#define NCBP_CLIPBOARD_H

#include <stddef.h>

/* Returns heap-allocated string or NULL. Caller frees. */
char *ncbp_clipboard_get(void);

/* Returns 0 on success. */
int ncbp_clipboard_set(const char *text, size_t len);

#endif
