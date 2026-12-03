#ifdef _WIN32

#include <string.h>
#include <stdio.h>
#include "ncbp/getopt.h"

char *optarg = NULL;
int   optind = 1;
int   opterr = 1;
int   optopt = '?';

static int optwhere = 1;

static void permute(char *const argv[], int from, int to)
{
    char *tmp = argv[from];
    for (int i = from; i > to; i--)
        ((char **)argv)[i] = argv[i - 1];
    ((char **)argv)[to] = tmp;
}

int getopt(int argc, char *const argv[], const char *optstring)
{
    optarg = NULL;

    if (optind >= argc || argv[optind] == NULL)
        return -1;

    if (argv[optind][0] != '-' || argv[optind][1] == '\0')
        return -1;

    if (strcmp(argv[optind], "--") == 0) {
        optind++;
        return -1;
    }

    char c = argv[optind][optwhere];
    const char *match = strchr(optstring, c);

    if (c == ':' || match == NULL) {
        optopt = c;
        if (opterr)
            fprintf(stderr, "%s: unknown option '-%c'\n", argv[0], c);
        if (argv[optind][++optwhere] == '\0') {
            optind++;
            optwhere = 1;
        }
        return '?';
    }

    if (match[1] == ':') {
        if (argv[optind][optwhere + 1] != '\0') {
            optarg = &((char *)argv[optind])[optwhere + 1];
            optind++;
            optwhere = 1;
        } else if (optind + 1 < argc) {
            optarg = (char *)argv[++optind];
            optind++;
            optwhere = 1;
        } else {
            optopt = c;
            if (opterr)
                fprintf(stderr, "%s: option '-%c' requires an argument\n", argv[0], c);
            optind++;
            optwhere = 1;
            return optstring[0] == ':' ? ':' : '?';
        }
    } else {
        if (argv[optind][++optwhere] == '\0') {
            optind++;
            optwhere = 1;
        }
    }

    return c;
}

int getopt_long(int argc, char *const argv[], const char *optstring,
                const struct option *longopts, int *longindex)
{
    optarg = NULL;

    if (optind >= argc || argv[optind] == NULL)
        return -1;

    if (argv[optind][0] != '-' || argv[optind][1] == '\0')
        return -1;

    if (strcmp(argv[optind], "--") == 0) {
        optind++;
        return -1;
    }

    if (argv[optind][0] == '-' && argv[optind][1] == '-') {
        const char *arg = argv[optind] + 2;
        const char *eq = strchr(arg, '=');
        size_t namelen = eq ? (size_t)(eq - arg) : strlen(arg);

        for (int i = 0; longopts[i].name; i++) {
            if (strncmp(longopts[i].name, arg, namelen) != 0 ||
                strlen(longopts[i].name) != namelen)
                continue;

            if (longindex)
                *longindex = i;

            optind++;

            if (longopts[i].has_arg == required_argument) {
                if (eq) {
                    optarg = (char *)(eq + 1);
                } else if (optind < argc) {
                    optarg = (char *)argv[optind++];
                } else {
                    if (opterr)
                        fprintf(stderr, "%s: option '--%s' requires an argument\n",
                                argv[0], longopts[i].name);
                    return '?';
                }
            } else if (longopts[i].has_arg == optional_argument) {
                if (eq)
                    optarg = (char *)(eq + 1);
            }

            if (longopts[i].flag) {
                *longopts[i].flag = longopts[i].val;
                return 0;
            }
            return longopts[i].val;
        }

        if (opterr)
            fprintf(stderr, "%s: unknown option '%s'\n", argv[0], argv[optind]);
        optind++;
        return '?';
    }

    return getopt(argc, argv, optstring);
}

#endif /* _WIN32 */
