#include "ncbp/ncbp.h"
#include "ncbp/getopt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>

static ncbp_client_t g_client;

static void signal_handler(int sig)
{
    (void)sig;
    g_client.running = 0;
}

static void usage(const char *prog)
{
    fprintf(stderr,
        "Usage: %s [options] [SERVER_HOST]\n"
        "Options:\n"
        "  -p, --port PORT          Server port (default: 31337)\n"
        "  -k, --passphrase KEY     Shared passphrase (default: netclipboard)\n"
        "  -n, --name NAME          Device name\n"
        "  -m, --mode MODE          Client mode: both (default), send, recv\n"
        "  --send-to NAMES          Only send clips to these peers (comma-separated)\n"
        "  --recv-from NAMES        Only receive clips from these peers (comma-separated)\n"
        "  --no-tls                 Disable TLS (testing only)\n"
        "  -i, --interactive        Interactive text input mode\n"
        "  -d, --discover           Discover server via mDNS\n"
        "  -v, --verbose            Verbose logging\n"
        "  -h, --help               Show this help\n",
        prog);
}

int main(int argc, char **argv)
{
    ncbp_platform_init();

    int port = NCBP_DEFAULT_PORT;
    const char *passphrase = "netclipboard";
    const char *device_name = NULL;
    ncbp_client_mode_t mode = NCBP_MODE_BOTH;
    const char *send_to_arg = NULL;
    const char *recv_from_arg = NULL;
    int use_tls = 1;
    int interactive = 0;
    int discover = 0;
    int verbose = 0;

    static struct option long_opts[] = {
        {"port",       required_argument, NULL, 'p'},
        {"passphrase", required_argument, NULL, 'k'},
        {"name",       required_argument, NULL, 'n'},
        {"mode",       required_argument, NULL, 'm'},
        {"send-to",    required_argument, NULL, 'S'},
        {"recv-from",  required_argument, NULL, 'R'},
        {"no-tls",     no_argument,       NULL, 'T'},
        {"interactive",no_argument,       NULL, 'i'},
        {"discover",   no_argument,       NULL, 'd'},
        {"verbose",    no_argument,       NULL, 'v'},
        {"help",       no_argument,       NULL, 'h'},
        {NULL, 0, NULL, 0},
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "p:k:n:m:idvh", long_opts, NULL)) != -1) {
        switch (opt) {
        case 'p': port = atoi(optarg); break;
        case 'k': passphrase = optarg; break;
        case 'n': device_name = optarg; break;
        case 'm':
            if (strcmp(optarg, "send") == 0) mode = NCBP_MODE_SEND;
            else if (strcmp(optarg, "recv") == 0) mode = NCBP_MODE_RECV;
            else if (strcmp(optarg, "both") == 0) mode = NCBP_MODE_BOTH;
            else {
                fprintf(stderr, "Error: --mode must be: both, send, or recv\n");
                return 1;
            }
            break;
        case 'S': send_to_arg = optarg; break;
        case 'R': recv_from_arg = optarg; break;
        case 'T': use_tls = 0; break;
        case 'i': interactive = 1; break;
        case 'd': discover = 1; break;
        case 'v': verbose = 1; break;
        case 'h': usage(argv[0]); return 0;
        default:  usage(argv[0]); return 1;
        }
    }

    ncbp_log_set_level(verbose ? NCBP_LOG_DEBUG : NCBP_LOG_INFO);

    const char *server_host = NULL;
    char discovered_host[64];

    if (discover) {
        printf("Searching for NCBP servers (3 seconds)...\n");
        ncbp_discovered_server_t servers[8];
        int found = ncbp_discover(servers, 8, 3);
        if (found <= 0) {
            fprintf(stderr, "No NCBP servers found on the network.\n");
            return 1;
        }
        for (int i = 0; i < found; i++) {
            struct in_addr addr;
            addr.s_addr = servers[i].ip;
            printf("  Found: %s at %s:%d\n",
                   servers[i].name, inet_ntoa(addr), servers[i].port);
        }
        struct in_addr addr;
        addr.s_addr = servers[0].ip;
        strncpy(discovered_host, inet_ntoa(addr), sizeof(discovered_host) - 1);
        server_host = discovered_host;
        port = servers[0].port;
        printf("Connecting to %s:%d\n", server_host, port);
    } else {
        if (optind >= argc) {
            fprintf(stderr, "Error: SERVER_HOST required (or use --discover)\n");
            usage(argv[0]);
            return 1;
        }
        server_host = argv[optind];
    }

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
#ifndef _WIN32
    signal(SIGPIPE, SIG_IGN);
#endif

    if (ncbp_client_init(&g_client, server_host, port, passphrase,
                        device_name, use_tls) != 0) {
        NCBP_ERROR("Failed to initialize client");
        return 1;
    }

    g_client.interactive = interactive;
    g_client.mode = mode;

    if (send_to_arg) {
        char buf[4096];
        strncpy(buf, send_to_arg, sizeof(buf) - 1);
        buf[sizeof(buf) - 1] = '\0';
        char *tok = strtok(buf, ",");
        while (tok && g_client.send_to_count < NCBP_MAX_CLIENTS) {
            while (*tok == ' ') tok++;
            char *end = tok + strlen(tok) - 1;
            while (end > tok && *end == ' ') *end-- = '\0';
            if (*tok)
                strncpy(g_client.send_to[g_client.send_to_count++], tok, NCBP_MAX_DEVICE_NAME);
            tok = strtok(NULL, ",");
        }
    }

    if (recv_from_arg) {
        char buf[4096];
        strncpy(buf, recv_from_arg, sizeof(buf) - 1);
        buf[sizeof(buf) - 1] = '\0';
        char *tok = strtok(buf, ",");
        while (tok && g_client.recv_from_count < NCBP_MAX_CLIENTS) {
            while (*tok == ' ') tok++;
            char *end = tok + strlen(tok) - 1;
            while (end > tok && *end == ' ') *end-- = '\0';
            if (*tok)
                strncpy(g_client.recv_from[g_client.recv_from_count++], tok, NCBP_MAX_DEVICE_NAME);
            tok = strtok(NULL, ",");
        }
    }

    if (ncbp_client_connect(&g_client) != 0) {
        NCBP_ERROR("Failed to connect");
        return 1;
    }

    ncbp_client_run(&g_client);
    ncbp_platform_cleanup();
    return 0;
}
