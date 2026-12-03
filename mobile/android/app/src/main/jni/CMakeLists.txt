cmake_minimum_required(VERSION 3.22.1)
project(ncbp_jni C)

set(CMAKE_C_STANDARD 11)

# ============================================================
# OpenSSL for Android — PREBUILT
#
# You must provide prebuilt OpenSSL libraries for each ABI.
# Download from: https://github.com/poemdistance/openssl-android-build
# or build yourself with: https://github.com/nicennnnnnnlee/openssl-cmake-android
#
# Expected layout:
#   mobile/android/openssl/
#     include/              (openssl/*.h headers)
#     lib/arm64-v8a/        (libssl.a, libcrypto.a)
#     lib/armeabi-v7a/      (libssl.a, libcrypto.a)
#     lib/x86_64/           (libssl.a, libcrypto.a)
# ============================================================

set(OPENSSL_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../../openssl)
set(OPENSSL_INCLUDE_DIR ${OPENSSL_ROOT}/include)
set(OPENSSL_LIB_DIR ${OPENSSL_ROOT}/lib/${ANDROID_ABI})

add_library(openssl_ssl STATIC IMPORTED)
set_target_properties(openssl_ssl PROPERTIES
    IMPORTED_LOCATION ${OPENSSL_LIB_DIR}/libssl.a)

add_library(openssl_crypto STATIC IMPORTED)
set_target_properties(openssl_crypto PROPERTIES
    IMPORTED_LOCATION ${OPENSSL_LIB_DIR}/libcrypto.a)

# NCBP library source from the main project
set(NCBP_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../src)
set(NCBP_INC ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../include)

add_library(ncbp_jni SHARED
    ncbp_jni.c
    ${NCBP_SRC}/protocol.c
    ${NCBP_SRC}/message.c
    ${NCBP_SRC}/crypto.c
    ${NCBP_SRC}/io.c
    ${NCBP_SRC}/client.c
    ${NCBP_SRC}/clipboard.c
    ${NCBP_SRC}/discovery.c
    ${NCBP_SRC}/log.c
)

target_include_directories(ncbp_jni PRIVATE
    ${NCBP_INC}
    ${OPENSSL_INCLUDE_DIR}
)

target_compile_options(ncbp_jni PRIVATE
    -Wall -Wextra -Wno-unused-parameter
    -DNCBP_ANDROID=1
)

target_link_libraries(ncbp_jni
    openssl_ssl
    openssl_crypto
    android
    log
)
