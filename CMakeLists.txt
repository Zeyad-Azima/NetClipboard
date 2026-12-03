cmake_minimum_required(VERSION 3.16)
project(ncbp C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Warnings
if(MSVC)
    add_compile_options(/W3 /wd4996)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS _WINSOCK_DEPRECATED_NO_WARNINGS)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wno-unused-parameter)
endif()

# Find OpenSSL
find_package(OpenSSL REQUIRED)

# Headers
include_directories(${CMAKE_SOURCE_DIR}/include)

# ---- libncbp (static library) ----
set(NCBP_SOURCES
    src/protocol.c
    src/message.c
    src/crypto.c
    src/io.c
    src/clipboard.c
    src/discovery.c
    src/log.c
    src/server.c
    src/client.c
)

if(WIN32)
    list(APPEND NCBP_SOURCES src/getopt.c)
endif()

add_library(ncbp STATIC ${NCBP_SOURCES})
target_include_directories(ncbp PUBLIC ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(ncbp PUBLIC OpenSSL::SSL OpenSSL::Crypto)

if(WIN32)
    target_link_libraries(ncbp PUBLIC ws2_32 iphlpapi)
else()
    target_link_libraries(ncbp PUBLIC pthread)
endif()

# ---- ncbp-server binary ----
add_executable(ncbp-server cmd/ncbp_server.c)
target_link_libraries(ncbp-server PRIVATE ncbp)

# ---- ncbp-client binary ----
add_executable(ncbp-client cmd/ncbp_client.c)
target_link_libraries(ncbp-client PRIVATE ncbp)

# ---- tests ----
enable_testing()
add_executable(ncbp-tests tests/test_main.c)
target_include_directories(ncbp-tests PRIVATE ${CMAKE_SOURCE_DIR}/tests)
target_link_libraries(ncbp-tests PRIVATE ncbp)
add_test(NAME ncbp-tests COMMAND ncbp-tests)

# ---- GTK3 GUI (optional, non-Windows) ----
if(NOT WIN32)
    find_package(PkgConfig)
    if(PKG_CONFIG_FOUND)
        pkg_check_modules(GTK3 gtk+-3.0)
    endif()

    if(GTK3_FOUND)
        add_executable(ncbp-server-gui gui/ncbp_server_gui.c)
        target_include_directories(ncbp-server-gui PRIVATE ${GTK3_INCLUDE_DIRS})
        target_link_libraries(ncbp-server-gui PRIVATE ncbp ${GTK3_LIBRARIES})
        target_compile_options(ncbp-server-gui PRIVATE ${GTK3_CFLAGS_OTHER})

        add_executable(ncbp-client-gui gui/ncbp_client_gui.c)
        target_include_directories(ncbp-client-gui PRIVATE ${GTK3_INCLUDE_DIRS})
        target_link_libraries(ncbp-client-gui PRIVATE ncbp ${GTK3_LIBRARIES})
        target_compile_options(ncbp-client-gui PRIVATE ${GTK3_CFLAGS_OTHER})

        install(TARGETS ncbp-server-gui ncbp-client-gui RUNTIME DESTINATION bin)
        message(STATUS "GTK3 found — building GUI applications")
    else()
        message(STATUS "GTK3 not found — GUI applications will not be built")
    endif()
endif()

# Install
install(TARGETS ncbp-server ncbp-client RUNTIME DESTINATION bin)
install(TARGETS ncbp ARCHIVE DESTINATION lib)
install(DIRECTORY include/ncbp DESTINATION include)
