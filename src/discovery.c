#include "ncbp/discovery.h"
#include "ncbp/log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#ifdef _WIN32
#include <iphlpapi.h>
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")
#else
#include <net/if.h>
#include <ifaddrs.h>
#include <poll.h>
#endif

/* DNS record types */
#define DNS_TYPE_A    1
#define DNS_TYPE_PTR  12
#define DNS_TYPE_TXT  16
#define DNS_TYPE_SRV  33

#define DNS_CLASS_IN       1
#define DNS_CLASS_FLUSH    0x8001  /* cache-flush + IN */
#define DNS_HDR_SIZE       12
#define MDNS_TTL           120

/* ---- DNS name encoding/decoding ---- */

static int dns_encode_name(const char *name, uint8_t *buf, int max)
{
    int pos = 0;
    const char *p = name;

    while (*p) {
        const char *dot = strchr(p, '.');
        int label_len = dot ? (int)(dot - p) : (int)strlen(p);
        if (label_len == 0) { p++; continue; }
        if (pos + 1 + label_len >= max) return -1;
        buf[pos++] = (uint8_t)label_len;
        memcpy(buf + pos, p, label_len);
        pos += label_len;
        p += label_len;
        if (*p == '.') p++;
    }
    if (pos >= max) return -1;
    buf[pos++] = 0;
    return pos;
}

static int dns_decode_name(const uint8_t *pkt, int pkt_len, int offset,
                           char *out, int out_max)
{
    int pos = offset;
    int out_pos = 0;
    int jumped = 0;
    int return_pos = -1;
    int loops = 0;

    while (pos < pkt_len && loops < 128) {
        loops++;
        uint8_t len = pkt[pos];

        if (len == 0) {
            pos++;
            break;
        }

        /* Compression pointer */
        if ((len & 0xC0) == 0xC0) {
            if (pos + 1 >= pkt_len) return -1;
            if (!jumped) return_pos = pos + 2;
            pos = ((len & 0x3F) << 8) | pkt[pos + 1];
            jumped = 1;
            continue;
        }

        pos++;
        if (pos + len > pkt_len) return -1;

        if (out_pos > 0 && out_pos < out_max - 1)
            out[out_pos++] = '.';
        int copy = (out_pos + len < out_max - 1) ? len : (out_max - 1 - out_pos);
        if (copy > 0) {
            memcpy(out + out_pos, pkt + pos, copy);
            out_pos += copy;
        }
        pos += len;
    }

    out[out_pos] = '\0';
    return jumped ? return_pos : pos;
}

/* ---- Get local IP ---- */

#ifdef _WIN32
static uint32_t get_local_ip(void)
{
    ULONG buf_len = 15000;
    PIP_ADAPTER_ADDRESSES addrs = NULL;
    uint32_t ip = 0;

    addrs = (PIP_ADAPTER_ADDRESSES)malloc(buf_len);
    if (!addrs) return 0;

    ULONG ret = GetAdaptersAddresses(AF_INET,
        GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
        NULL, addrs, &buf_len);

    if (ret == ERROR_BUFFER_OVERFLOW) {
        free(addrs);
        addrs = (PIP_ADAPTER_ADDRESSES)malloc(buf_len);
        if (!addrs) return 0;
        ret = GetAdaptersAddresses(AF_INET,
            GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
            NULL, addrs, &buf_len);
    }

    if (ret != NO_ERROR) {
        free(addrs);
        return 0;
    }

    for (PIP_ADAPTER_ADDRESSES cur = addrs; cur; cur = cur->Next) {
        if (cur->OperStatus != IfOperStatusUp) continue;
        if (cur->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        PIP_ADAPTER_UNICAST_ADDRESS ua = cur->FirstUnicastAddress;
        if (ua && ua->Address.lpSockaddr->sa_family == AF_INET) {
            ip = ((struct sockaddr_in *)ua->Address.lpSockaddr)->sin_addr.s_addr;
            break;
        }
    }

    free(addrs);
    return ip;
}
#else
static uint32_t get_local_ip(void)
{
    struct ifaddrs *ifs, *ifa;
    uint32_t ip = 0;

    if (getifaddrs(&ifs) != 0) return 0;
    for (ifa = ifs; ifa; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) continue;
        if (ifa->ifa_flags & IFF_LOOPBACK) continue;
        if (!(ifa->ifa_flags & IFF_UP)) continue;
        ip = ((struct sockaddr_in *)ifa->ifa_addr)->sin_addr.s_addr;
        break;
    }
    freeifaddrs(ifs);
    return ip;
}
#endif

/* ---- Multicast socket ---- */

static ncbp_socket_t mdns_socket(void)
{
    ncbp_socket_t sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == NCBP_INVALID_SOCKET) return NCBP_INVALID_SOCKET;

    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&reuse, sizeof(reuse));
#ifdef SO_REUSEPORT
    setsockopt(sock, SOL_SOCKET, SO_REUSEPORT, (const char *)&reuse, sizeof(reuse));
#endif

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(NCBP_MDNS_PORT);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        ncbp_closesocket(sock);
        return NCBP_INVALID_SOCKET;
    }

    struct ip_mreq mreq;
    inet_pton(AF_INET, NCBP_MDNS_ADDR, &mreq.imr_multiaddr);
    mreq.imr_interface.s_addr = INADDR_ANY;
    setsockopt(sock, IPPROTO_IP, IP_ADD_MEMBERSHIP, (const char *)&mreq, sizeof(mreq));

    uint8_t ttl = 255;
    setsockopt(sock, IPPROTO_IP, IP_MULTICAST_TTL, (const char *)&ttl, sizeof(ttl));

    uint8_t loop = 1;
    setsockopt(sock, IPPROTO_IP, IP_MULTICAST_LOOP, (const char *)&loop, sizeof(loop));

    return sock;
}

static void mdns_send(ncbp_socket_t sock, const uint8_t *buf, int len)
{
    struct sockaddr_in dest;
    memset(&dest, 0, sizeof(dest));
    dest.sin_family = AF_INET;
    dest.sin_port = htons(NCBP_MDNS_PORT);
    inet_pton(AF_INET, NCBP_MDNS_ADDR, &dest.sin_addr);
    sendto(sock, (const char *)buf, len, 0, (struct sockaddr *)&dest, sizeof(dest));
}

/* ---- Announcer (server side) ---- */

int ncbp_announcer_init(ncbp_announcer_t *a, const char *name, uint16_t port,
                       int psk_required)
{
    memset(a, 0, sizeof(*a));
    snprintf(a->service_name, sizeof(a->service_name), "%s._ncbp._tcp.local", name);
    gethostname(a->hostname, sizeof(a->hostname) - 7);
    strcat(a->hostname, ".local");
    a->port = port;
    a->psk_required = psk_required;
    a->ip = get_local_ip();

    a->sock = mdns_socket();
    if (a->sock == NCBP_INVALID_SOCKET) {
        NCBP_WARN("mDNS socket failed: %s", strerror(errno));
        return -1;
    }
    a->running = 1;
    return 0;
}

int ncbp_announcer_send(ncbp_announcer_t *a)
{
    uint8_t pkt[1500];
    int pos = 0;

    /* DNS header: response, authoritative, 4 answers */
    memset(pkt, 0, DNS_HDR_SIZE);
    pkt[2] = 0x84; /* QR=1, AA=1 */
    pkt[7] = 4;    /* ANCOUNT = 4 */
    pos = DNS_HDR_SIZE;

    /* 1. PTR record: _ncbp._tcp.local -> servicename._ncbp._tcp.local */
    int n = dns_encode_name("_ncbp._tcp.local", pkt + pos, sizeof(pkt) - pos);
    if (n < 0) return -1;
    pos += n;
    pkt[pos++] = 0; pkt[pos++] = DNS_TYPE_PTR;   /* TYPE */
    pkt[pos++] = 0; pkt[pos++] = DNS_CLASS_IN;    /* CLASS */
    uint32_t ttl_n = htonl(MDNS_TTL);
    memcpy(pkt + pos, &ttl_n, 4); pos += 4;       /* TTL */
    int rdata_start = pos;
    pos += 2; /* RDLENGTH placeholder */
    n = dns_encode_name(a->service_name, pkt + pos, sizeof(pkt) - pos);
    if (n < 0) return -1;
    uint16_t rdlen = htons((uint16_t)n);
    memcpy(pkt + rdata_start, &rdlen, 2);
    pos += n;

    /* 2. SRV record: servicename._ncbp._tcp.local -> hostname:port */
    n = dns_encode_name(a->service_name, pkt + pos, sizeof(pkt) - pos);
    if (n < 0) return -1;
    pos += n;
    pkt[pos++] = 0; pkt[pos++] = DNS_TYPE_SRV;
    uint16_t cls = htons(DNS_CLASS_FLUSH);
    memcpy(pkt + pos, &cls, 2); pos += 2;
    memcpy(pkt + pos, &ttl_n, 4); pos += 4;
    rdata_start = pos;
    pos += 2; /* RDLENGTH placeholder */
    /* Priority=0, Weight=0, Port */
    pkt[pos++] = 0; pkt[pos++] = 0; /* priority */
    pkt[pos++] = 0; pkt[pos++] = 0; /* weight */
    uint16_t port_n = htons(a->port);
    memcpy(pkt + pos, &port_n, 2); pos += 2;
    n = dns_encode_name(a->hostname, pkt + pos, sizeof(pkt) - pos);
    if (n < 0) return -1;
    rdlen = htons((uint16_t)(6 + n));
    memcpy(pkt + rdata_start, &rdlen, 2);
    pos += n;

    /* 3. TXT record */
    n = dns_encode_name(a->service_name, pkt + pos, sizeof(pkt) - pos);
    if (n < 0) return -1;
    pos += n;
    pkt[pos++] = 0; pkt[pos++] = DNS_TYPE_TXT;
    memcpy(pkt + pos, &cls, 2); pos += 2;
    memcpy(pkt + pos, &ttl_n, 4); pos += 4;
    rdata_start = pos;
    pos += 2;
    /* TXT strings: length-prefixed key=value */
    const char *txt1 = "version=1";
    pkt[pos++] = (uint8_t)strlen(txt1);
    memcpy(pkt + pos, txt1, strlen(txt1)); pos += (int)strlen(txt1);
    char txt2[32];
    snprintf(txt2, sizeof(txt2), "psk=%s", a->psk_required ? "true" : "false");
    pkt[pos++] = (uint8_t)strlen(txt2);
    memcpy(pkt + pos, txt2, strlen(txt2)); pos += (int)strlen(txt2);
    int txt_len = pos - rdata_start - 2;
    rdlen = htons((uint16_t)txt_len);
    memcpy(pkt + rdata_start, &rdlen, 2);

    /* 4. A record: hostname.local -> IP */
    n = dns_encode_name(a->hostname, pkt + pos, sizeof(pkt) - pos);
    if (n < 0) return -1;
    pos += n;
    pkt[pos++] = 0; pkt[pos++] = DNS_TYPE_A;
    memcpy(pkt + pos, &cls, 2); pos += 2;
    memcpy(pkt + pos, &ttl_n, 4); pos += 4;
    rdlen = htons(4);
    memcpy(pkt + pos, &rdlen, 2); pos += 2;
    memcpy(pkt + pos, &a->ip, 4); pos += 4;

    mdns_send(a->sock, pkt, pos);
    return 0;
}

void ncbp_announcer_close(ncbp_announcer_t *a)
{
    a->running = 0;
    if (a->sock != NCBP_INVALID_SOCKET) {
        ncbp_closesocket(a->sock);
        a->sock = NCBP_INVALID_SOCKET;
    }
}

/* ---- Discovery (client side) ---- */

int ncbp_discover(ncbp_discovered_server_t *servers, int max_servers,
                 int timeout_sec)
{
    ncbp_socket_t sock = mdns_socket();
    if (sock == NCBP_INVALID_SOCKET) return -1;

    /* Send PTR query for _ncbp._tcp.local */
    uint8_t query[512];
    memset(query, 0, DNS_HDR_SIZE);
    query[5] = 1; /* QDCOUNT = 1 */
    int pos = DNS_HDR_SIZE;
    int n = dns_encode_name("_ncbp._tcp.local", query + pos, sizeof(query) - pos);
    if (n < 0) { ncbp_closesocket(sock); return -1; }
    pos += n;
    query[pos++] = 0; query[pos++] = DNS_TYPE_PTR;
    query[pos++] = 0; query[pos++] = DNS_CLASS_IN;

    mdns_send(sock, query, pos);

    int found = 0;

#ifdef _WIN32
    WSAPOLLFD pfd;
    pfd.fd = sock;
    pfd.events = POLLIN;
    pfd.revents = 0;
#else
    struct pollfd pfd = { .fd = sock, .events = POLLIN };
#endif

    int remaining_ms = timeout_sec * 1000;
    while (remaining_ms > 0 && found < max_servers) {
#ifdef _WIN32
        int ret = WSAPoll(&pfd, 1, remaining_ms < 500 ? remaining_ms : 500);
#else
        int ret = poll(&pfd, 1, remaining_ms < 500 ? remaining_ms : 500);
#endif
        remaining_ms -= 500;
        if (ret <= 0) continue;

        uint8_t buf[4096];
        struct sockaddr_in from;
        socklen_t fromlen = sizeof(from);
        int len = (int)recvfrom(sock, (char *)buf, sizeof(buf), 0,
                               (struct sockaddr *)&from, &fromlen);
        if (len < DNS_HDR_SIZE) continue;

        /* Check it's a response */
        if (!(buf[2] & 0x80)) continue;

        int ancount = (buf[6] << 8) | buf[7];
        int offset = DNS_HDR_SIZE;

        /* Skip questions */
        int qdcount = (buf[4] << 8) | buf[5];
        for (int i = 0; i < qdcount && offset < len; i++) {
            char tmp[256];
            offset = dns_decode_name(buf, len, offset, tmp, sizeof(tmp));
            if (offset < 0) break;
            offset += 4; /* QTYPE + QCLASS */
        }
        if (offset < 0) continue;

        /* Parse answers looking for SRV, TXT, A records for _ncbp._tcp */
        ncbp_discovered_server_t *cur = NULL;
        for (int i = 0; i < ancount && offset + 10 < len; i++) {
            char rname[256];
            offset = dns_decode_name(buf, len, offset, rname, sizeof(rname));
            if (offset < 0) break;
            if (offset + 10 > len) break;

            uint16_t rtype = (buf[offset] << 8) | buf[offset + 1];
            offset += 4; /* TYPE + CLASS */
            offset += 4; /* TTL */
            uint16_t rdlength = (buf[offset] << 8) | buf[offset + 1];
            offset += 2;

            if (offset + rdlength > len) break;

            /* Check if this is for an NCBP service */
            if (strstr(rname, "_ncbp._tcp.local")) {
                if (!cur && found < max_servers) {
                    cur = &servers[found];
                    memset(cur, 0, sizeof(*cur));
                    cur->ip = from.sin_addr.s_addr;
                }
            }

            if (cur && rtype == DNS_TYPE_SRV && rdlength >= 6) {
                cur->port = (buf[offset + 4] << 8) | buf[offset + 5];
                dns_decode_name(buf, len, offset + 6, cur->host, sizeof(cur->host));
            }
            else if (cur && rtype == DNS_TYPE_TXT) {
                int toff = offset;
                int tend = offset + rdlength;
                while (toff < tend) {
                    uint8_t tlen = buf[toff++];
                    if (toff + tlen > tend) break;
                    char kv[256] = {0};
                    memcpy(kv, buf + toff, tlen < 255 ? tlen : 255);
                    toff += tlen;
                    if (strncmp(kv, "psk=", 4) == 0)
                        cur->psk_required = strcmp(kv + 4, "true") == 0;
                    else if (strncmp(kv, "version=", 8) == 0)
                        cur->version = atoi(kv + 8);
                }
            }
            else if (rtype == DNS_TYPE_A && rdlength == 4) {
                if (cur)
                    memcpy(&cur->ip, buf + offset, 4);
            }
            else if (cur && rtype == DNS_TYPE_PTR) {
                dns_decode_name(buf, len, offset, cur->name, sizeof(cur->name));
            }

            offset += rdlength;

            /* If we got a port, this entry is complete */
            if (cur && cur->port > 0) {
                struct in_addr addr;
                addr.s_addr = cur->ip;
                if (cur->host[0] == '\0')
                    inet_ntop(AF_INET, &addr, cur->host, sizeof(cur->host));
                if (cur->name[0] == '\0')
                    strncpy(cur->name, cur->host, sizeof(cur->name) - 1);
                found++;
                cur = NULL;
            }
        }
    }

    ncbp_closesocket(sock);
    return found;
}
