#include "ncbp/protocol.h"
#include <string.h>
#include <openssl/rand.h>

#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <sys/time.h>
#endif

static void write_u16(uint8_t *p, uint16_t v) { v = htons(v); memcpy(p, &v, 2); }
static void write_u32(uint8_t *p, uint32_t v) { v = htonl(v); memcpy(p, &v, 4); }

static void write_u64(uint8_t *p, uint64_t v)
{
    uint32_t hi = htonl((uint32_t)(v >> 32));
    uint32_t lo = htonl((uint32_t)(v & 0xFFFFFFFF));
    memcpy(p, &hi, 4);
    memcpy(p + 4, &lo, 4);
}

static uint16_t read_u16(const uint8_t *p)
{
    uint16_t v;
    memcpy(&v, p, 2);
    return ntohs(v);
}

static uint32_t read_u32(const uint8_t *p)
{
    uint32_t v;
    memcpy(&v, p, 4);
    return ntohl(v);
}

static uint64_t read_u64(const uint8_t *p)
{
    uint32_t hi, lo;
    memcpy(&hi, p, 4);
    memcpy(&lo, p + 4, 4);
    return ((uint64_t)ntohl(hi) << 32) | (uint64_t)ntohl(lo);
}

int ncbp_header_pack(const ncbp_header_t *h, uint8_t buf[NCBP_HEADER_SIZE])
{
    write_u16(buf + 0,  h->magic);
    buf[2] = h->version;
    buf[3] = h->type;
    write_u16(buf + 4,  h->flags);
    write_u16(buf + 6,  h->msg_id);
    write_u32(buf + 8,  h->payload_length);
    write_u64(buf + 12, h->timestamp);
    memcpy(buf + 20, h->device_id, NCBP_DEVICE_ID_LEN);
    return 0;
}

int ncbp_header_unpack(const uint8_t buf[NCBP_HEADER_SIZE], ncbp_header_t *h)
{
    h->magic          = read_u16(buf + 0);
    h->version        = buf[2];
    h->type           = buf[3];
    h->flags          = read_u16(buf + 4);
    h->msg_id         = read_u16(buf + 6);
    h->payload_length = read_u32(buf + 8);
    h->timestamp      = read_u64(buf + 12);
    memcpy(h->device_id, buf + 20, NCBP_DEVICE_ID_LEN);

    if (h->magic != NCBP_MAGIC)
        return -1;
    if (h->version != NCBP_VERSION)
        return -2;
    return 0;
}

#ifdef _WIN32
uint64_t ncbp_timestamp_now(void)
{
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    uint64_t t = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    t -= 116444736000000000ULL;
    return t / 10000;
}
#else
uint64_t ncbp_timestamp_now(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000 + (uint64_t)tv.tv_usec / 1000;
}
#endif

void ncbp_generate_device_id(uint8_t out[NCBP_DEVICE_ID_LEN])
{
    RAND_bytes(out, NCBP_DEVICE_ID_LEN);
    out[6] = (out[6] & 0x0F) | 0x40;
    out[8] = (out[8] & 0x3F) | 0x80;
}
