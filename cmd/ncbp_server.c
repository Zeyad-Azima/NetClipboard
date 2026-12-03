#include "ncbp/ncbp.h"
#include "ncbp/getopt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>

static ncbp_server_t g_server;
static ncbp_announcer_t g_announcer;
static int g_mdns_active = 0;

static void signal_handler(int sig)
{
    (void)sig;
    NCBP_INFO("Caught signal, shutting down...");
    ncbp_server_stop(&g_server);
}

static void *mdns_thread(void *arg)
{
    ncbp_announcer_t *a = arg;
    while (a->running) {
        ncbp_announcer_send(a);
        ncbp_sleep_ms(60000);
    }
    return NULL;
}

static void usage(const char *prog)
{
    fprintf(stderr,
        "Usage: %s [options]\n"
        "Options:\n"
        "  -H, --host ADDR      Bind address (default: 0.0.0.0)\n"
        "  -p, --port PORT      Listen port (default: 31337)\n"
        "  -k, --passphrase KEY Shared passphrase (default: netclipboard)\n"
        "  -n, --name NAME      Server name for mDNS (default: NCBP-Server)\n"
        "  --no-tls             Disable TLS (testing only)\n"
        "  --no-mdns            Disable mDNS announcement\n"
        "  --cert PATH          TLS certificate file\n"
        "  --key PATH           TLS private key file\n"
        "  -v, --verbose        Verbose logging\n"
        "  -h, --help           Show this help\n",
        prog);
}

int main(int argc, char **argv)
{
    ncbp_platform_init();
    const char *host = "0.0.0.0";
    int port = NCBP_DEFAULT_PORT;
    const char *passphrase = "netclipboard";
    const char *server_name = "NCBP-Server";
    int use_tls = 1;
    int use_mdns = 1;
    int verbose = 0;
    const char *cert_path = NULL;
    const char *key_path = NULL;

    static struct option long_opts[] = {
        {"host",       required_argument, NULL, 'H'},
        {"port",       required_argument, NULL, 'p'},
        {"passphrase", required_argument, NULL, 'k'},
        {"name",       required_argument, NULL, 'n'},
        {"no-tls",     no_argument,       NULL, 'T'},
        {"no-mdns",    no_argument,       NULL, 'M'},
        {"cert",       required_argument, NULL, 'C'},
        {"key",        required_argument, NULL, 'K'},
        {"verbose",    no_argument,       NULL, 'v'},
        {"help",       no_argument,       NULL, 'h'},
        {NULL, 0, NULL, 0},
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "H:p:k:n:vh", long_opts, NULL)) != -1) {
        switch (opt) {
        case 'H': host = optarg; break;
        case 'p': port = atoi(optarg); break;
        case 'k': passphrase = optarg; break;
        case 'n': server_name = optarg; break;
        case 'T': use_tls = 0; break;
        case 'M': use_mdns = 0; break;
        case 'C': cert_path = optarg; break;
        case 'K': key_path = optarg; break;
        case 'v': verbose = 1; break;
        case 'h': usage(argv[0]); return 0;
        default:  usage(argv[0]); return 1;
        }
    }

    ncbp_log_set_level(verbose ? NCBP_LOG_DEBUG : NCBP_LOG_INFO);

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
#ifndef _WIN32
    signal(SIGPIPE, SIG_IGN);
#endif

    if (ncbp_server_init(&g_server, host, port, passphrase, use_tls,
                        cert_path, key_path) != 0) {
        NCBP_ERROR("Failed to initialize server");
        return 1;
    }

    /* mDNS announcement */
    if (use_mdns) {
        if (ncbp_announcer_init(&g_announcer, server_name, (uint16_t)port, 1) == 0) {
            g_mdns_active = 1;
            ncbp_thread_t tid;
            ncbp_thread_create(&tid, mdns_thread, &g_announcer);
            ncbp_thread_detach(tid);
            NCBP_INFO("mDNS announced as %s", server_name);
        } else {
            NCBP_WARN("mDNS announcement failed (continuing without it)");
        }
    }

    NCBP_INFO("Press Ctrl+C to stop");
    ncbp_server_start(&g_server);

    if (g_mdns_active)
        ncbp_announcer_close(&g_announcer);

    ncbp_platform_cleanup();
    return 0;
}
