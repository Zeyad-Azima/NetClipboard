#ifndef NCBP_PLATFORM_H
#define NCBP_PLATFORM_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

/* ================================================================
 *  Section 1: Windows vs POSIX base includes
 * ================================================================ */

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <io.h>
#include <direct.h>
#include <sys/types.h>
#include <sys/stat.h>

#else /* POSIX */

#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <netdb.h>
#include <sys/stat.h>
#include <pthread.h>
#include <signal.h>
#include <strings.h>

#endif

/* ================================================================
 *  Section 2: Socket types
 * ================================================================ */

#ifdef _WIN32

typedef SOCKET ncbp_socket_t;
#define NCBP_INVALID_SOCKET INVALID_SOCKET

#else

typedef int ncbp_socket_t;
#define NCBP_INVALID_SOCKET (-1)

#endif

/* ================================================================
 *  Section 3: Socket close
 * ================================================================ */

static inline int ncbp_closesocket(ncbp_socket_t s)
{
#ifdef _WIN32
    return closesocket(s);
#else
    return close(s);
#endif
}

/* ================================================================
 *  Section 4: Socket I/O (plain, non-TLS)
 * ================================================================ */

#ifdef _WIN32
typedef intptr_t ssize_t;
#endif

static inline ssize_t ncbp_socket_read(ncbp_socket_t s, void *buf, size_t len)
{
#ifdef _WIN32
    return recv(s, (char *)buf, (int)len, 0);
#else
    return read(s, buf, len);
#endif
}

static inline ssize_t ncbp_socket_write(ncbp_socket_t s, const void *buf, size_t len)
{
#ifdef _WIN32
    return send(s, (const char *)buf, (int)len, 0);
#else
    return write(s, buf, len);
#endif
}

/* ================================================================
 *  Section 5: Byte order (htons, htonl, ntohs, ntohl)
 *  On Windows these come from <winsock2.h>, already included.
 *  On POSIX they come from <arpa/inet.h>, already included.
 * ================================================================ */

/* ================================================================
 *  Section 6: Threading
 * ================================================================ */

#ifdef _WIN32

typedef HANDLE ncbp_thread_t;
typedef CRITICAL_SECTION ncbp_mutex_t;

typedef struct {
    void *(*func)(void *);
    void *arg;
} ncbp_thread_trampoline_t;

static DWORD WINAPI ncbp_thread_trampoline_(LPVOID param)
{
    ncbp_thread_trampoline_t *t = (ncbp_thread_trampoline_t *)param;
    void *(*func)(void *) = t->func;
    void *arg = t->arg;
    free(t);
    func(arg);
    return 0;
}

static inline int ncbp_thread_create(ncbp_thread_t *t, void *(*func)(void *), void *arg)
{
    ncbp_thread_trampoline_t *tramp = (ncbp_thread_trampoline_t *)malloc(sizeof(*tramp));
    if (!tramp) return -1;
    tramp->func = func;
    tramp->arg = arg;
    *t = CreateThread(NULL, 2 * 1024 * 1024, ncbp_thread_trampoline_, tramp, 0, NULL);
    if (*t == NULL) { free(tramp); return -1; }
    return 0;
}

static inline int ncbp_thread_join(ncbp_thread_t t)
{
    WaitForSingleObject(t, INFINITE);
    CloseHandle(t);
    return 0;
}

static inline int ncbp_thread_detach(ncbp_thread_t t)
{
    CloseHandle(t);
    return 0;
}

static inline int ncbp_mutex_init(ncbp_mutex_t *m)
{
    InitializeCriticalSection(m);
    return 0;
}

static inline int ncbp_mutex_lock(ncbp_mutex_t *m)
{
    EnterCriticalSection(m);
    return 0;
}

static inline int ncbp_mutex_unlock(ncbp_mutex_t *m)
{
    LeaveCriticalSection(m);
    return 0;
}

static inline int ncbp_mutex_destroy(ncbp_mutex_t *m)
{
    DeleteCriticalSection(m);
    return 0;
}

#else /* POSIX */

typedef pthread_t ncbp_thread_t;
typedef pthread_mutex_t ncbp_mutex_t;

static inline int ncbp_thread_create(ncbp_thread_t *t, void *(*func)(void *), void *arg)
{
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 2 * 1024 * 1024);
    int rc = pthread_create(t, &attr, func, arg);
    pthread_attr_destroy(&attr);
    return rc;
}

static inline int ncbp_thread_join(ncbp_thread_t t)
{
    return pthread_join(t, NULL);
}

static inline int ncbp_thread_detach(ncbp_thread_t t)
{
    return pthread_detach(t);
}

static inline int ncbp_mutex_init(ncbp_mutex_t *m)
{
    return pthread_mutex_init(m, NULL);
}

static inline int ncbp_mutex_lock(ncbp_mutex_t *m)
{
    return pthread_mutex_lock(m);
}

static inline int ncbp_mutex_unlock(ncbp_mutex_t *m)
{
    return pthread_mutex_unlock(m);
}

static inline int ncbp_mutex_destroy(ncbp_mutex_t *m)
{
    return pthread_mutex_destroy(m);
}

#endif

/* ================================================================
 *  Section 7: Sleep
 * ================================================================ */

static inline void ncbp_sleep_ms(unsigned int ms)
{
#ifdef _WIN32
    Sleep(ms);
#else
    usleep((useconds_t)ms * 1000);
#endif
}

/* ================================================================
 *  Section 8: String compatibility
 * ================================================================ */

#ifdef _WIN32
#define strcasecmp  _stricmp
#define strncasecmp _strnicmp
#endif

/* ================================================================
 *  Section 9: File access and filesystem
 * ================================================================ */

#ifdef _WIN32

#define ncbp_access(path, mode) _access((path), (mode))
#define chmod _chmod

static inline int ncbp_mkdir(const char *path)
{
    return _mkdir(path);
}

#else

#define ncbp_access(path, mode) access((path), (mode))

static inline int ncbp_mkdir(const char *path)
{
    return mkdir(path, 0755);
}

#endif

/* ================================================================
 *  Section 10: Signal compatibility
 * ================================================================ */

#ifdef _WIN32
#ifndef SIGPIPE
#define SIGPIPE 0
#endif
#endif

/* ================================================================
 *  Section 11: Hostname
 * ================================================================ */

static inline int ncbp_gethostname(char *buf, size_t len)
{
#ifdef _WIN32
    return gethostname(buf, (int)len);
#else
    return gethostname(buf, len);
#endif
}

/* ================================================================
 *  Section 12: Platform init / cleanup (Winsock)
 * ================================================================ */

static inline int ncbp_platform_init(void)
{
#ifdef _WIN32
    WSADATA wsa;
    return WSAStartup(MAKEWORD(2, 2), &wsa) == 0 ? 0 : -1;
#else
    return 0;
#endif
}

static inline void ncbp_platform_cleanup(void)
{
#ifdef _WIN32
    WSACleanup();
#endif
}

/* ================================================================
 *  Section 13: localtime_r
 * ================================================================ */

#ifdef _WIN32
#define localtime_r(timep, result) localtime_s((result), (timep))
#endif

/* ================================================================
 *  Section 15: Socket shutdown constants
 * ================================================================ */

#ifdef _WIN32
#ifndef SHUT_RDWR
#define SHUT_RDWR SD_BOTH
#endif
#ifndef SHUT_RD
#define SHUT_RD SD_RECEIVE
#endif
#ifndef SHUT_WR
#define SHUT_WR SD_SEND
#endif
#endif

#endif /* NCBP_PLATFORM_H */
