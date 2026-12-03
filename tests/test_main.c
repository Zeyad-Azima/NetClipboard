#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Minimal test framework */
static int g_tests_run = 0;
static int g_tests_passed = 0;
static int g_tests_failed = 0;

#define TEST(name) static int name(void)
#define RUN_TEST(name) do { \
    g_tests_run++; \
    printf("  %-50s ", #name); \
    fflush(stdout); \
    if (name() == 0) { \
        printf("PASS\n"); \
        g_tests_passed++; \
    } else { \
        printf("FAIL\n"); \
        g_tests_failed++; \
    } \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "\n    ASSERT FAILED: %s (%s:%d)\n", #cond, __FILE__, __LINE__); \
        return 1; \
    } \
} while(0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_NE(a, b) ASSERT((a) != (b))
#define ASSERT_MEM_EQ(a, b, n) ASSERT(memcmp((a), (b), (n)) == 0)
#define ASSERT_STR_EQ(a, b) ASSERT(strcmp((a), (b)) == 0)

/* Pull in the actual tests */
#include "test_protocol.c"
#include "test_message.c"
#include "test_integration.c"

int main(void)
{
    printf("NCBP Test Suite\n");
    printf("==============\n\n");

    printf("[Protocol]\n");
    RUN_TEST(test_header_pack_unpack);
    RUN_TEST(test_header_invalid_magic);
    RUN_TEST(test_timestamp);
    RUN_TEST(test_device_id_generation);

    printf("\n[Crypto]\n");
    RUN_TEST(test_psk_derivation);
    RUN_TEST(test_psk_deterministic);
    RUN_TEST(test_auth_hash_verify);
    RUN_TEST(test_auth_hash_wrong_psk);
    RUN_TEST(test_sha256);

    printf("\n[Messages]\n");
    RUN_TEST(test_hello_roundtrip);
    RUN_TEST(test_welcome_roundtrip);
    RUN_TEST(test_clip_roundtrip);
    RUN_TEST(test_clip_hash_integrity);
    RUN_TEST(test_clip_unicode);
    RUN_TEST(test_ping_pong);
    RUN_TEST(test_peer_join_roundtrip);
    RUN_TEST(test_error_roundtrip);
    RUN_TEST(test_bye);

    printf("\n[Integration]\n");
    RUN_TEST(test_server_client_connect);
    RUN_TEST(test_server_auth_failure);
    RUN_TEST(test_clip_broadcast);
    RUN_TEST(test_peer_join_notification);

    printf("\n==============\n");
    printf("Results: %d/%d passed", g_tests_passed, g_tests_run);
    if (g_tests_failed > 0)
        printf(", %d FAILED", g_tests_failed);
    printf("\n");

    return g_tests_failed > 0 ? 1 : 0;
}
