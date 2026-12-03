#ifndef NCBP_DISCOVERY_H
#define NCBP_DISCOVERY_H

#include <stdint.h>
#include "platform.h"

#define NCBP_MDNS_ADDR   "224.0.0.251"
#define NCBP_MDNS_PORT   5353
#define NCBP_SERVICE_TYPE "_ncbp._tcp.local."

typedef struct {
    char     name[256];
    char     host[256];
    uint32_t ip;
    uint16_t port;
    int      psk_required;
    int      version;
} ncbp_discovered_server_t;

typedef struct {
    ncbp_socket_t sock;
    char     service_name[256];
    char     hostname[256];
    uint32_t ip;
    uint16_t port;
    int      psk_required;
    int      running;
} ncbp_announcer_t;

/* Server-side: announce NCBP service via mDNS */
int  ncbp_announcer_init(ncbp_announcer_t *a, const char *name, uint16_t port, int psk_required);
int  ncbp_announcer_send(ncbp_announcer_t *a);
void ncbp_announcer_close(ncbp_announcer_t *a);

/* Client-side: discover NCBP servers via mDNS */
int ncbp_discover(ncbp_discovered_server_t *servers, int max_servers,
                 int timeout_sec);

#endif
