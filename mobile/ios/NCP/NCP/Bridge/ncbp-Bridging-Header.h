#ifndef NCBP_Bridging_Header_h
#define NCBP_Bridging_Header_h

#include <stdint.h>
#include <stddef.h>

#include "ncbp/protocol.h"
#include "ncbp/message.h"
#include "ncbp/crypto.h"
#include "ncbp/io.h"
#include "ncbp/client.h"
#include "ncbp/discovery.h"
#include "ncbp/log.h"

/*
 * iOS-specific C helpers that wrap the ncbp_client_t API for easier Swift interop.
 * Defined in NcbpBridgeHelpers.c (add to the target alongside the library sources).
 */

typedef void (*ncbp_ios_clip_callback)(const char *text, size_t len,
                                      const char *source_name, void *ctx);
typedef void (*ncbp_ios_peer_callback)(const char *name, int joined, void *ctx);

typedef struct {
    ncbp_client_t client;
    ncbp_ios_clip_callback clip_cb;
    ncbp_ios_peer_callback peer_cb;
    void *cb_ctx;
} ncbp_ios_client_t;

int  ncbp_ios_init(ncbp_ios_client_t *c, const char *host, int port,
                  const char *passphrase, const char *device_name, int use_tls);
int  ncbp_ios_connect(ncbp_ios_client_t *c);
void ncbp_ios_disconnect(ncbp_ios_client_t *c);
int  ncbp_ios_send_clip(ncbp_ios_client_t *c, const char *text, size_t len);
int  ncbp_ios_peer_count(ncbp_ios_client_t *c);
int  ncbp_ios_peer_name(ncbp_ios_client_t *c, int index, char *buf, size_t buf_len);
void ncbp_ios_set_mode(ncbp_ios_client_t *c, int mode);
int  ncbp_ios_is_connected(ncbp_ios_client_t *c);

#endif
