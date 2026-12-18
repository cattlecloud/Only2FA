# Copyright (c) 2026 CattleCloud LLC
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.22)

project(only2fa VERSION 0.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ONLY2FA_BUILD_TESTS "Build the Only2FA unit tests" ON)
option(ONLY2FA_WERROR "Treat compiler warnings as errors" OFF)

set(ONLY2FA_VERSION "${PROJECT_VERSION}" CACHE STRING "Only2FA application version")
if(NOT ONLY2FA_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "ONLY2FA_VERSION must look like 1.2.3 (got '${ONLY2FA_VERSION}')")
endif()

set(ONLY2FA_RELEASE_DATE "" CACHE STRING "Only2FA release date (YYYY-MM-DD)")
if(NOT ONLY2FA_RELEASE_DATE)
    if(DEFINED ENV{ONLY2FA_RELEASE_DATE} AND NOT "$ENV{ONLY2FA_RELEASE_DATE}" STREQUAL "")
        set(ONLY2FA_RELEASE_DATE "$ENV{ONLY2FA_RELEASE_DATE}")
    endif()
endif()
if(NOT ONLY2FA_RELEASE_DATE AND DEFINED ENV{SOURCE_DATE_EPOCH} AND NOT "$ENV{SOURCE_DATE_EPOCH}" STREQUAL "")
    execute_process(
        COMMAND date -u -d "@$ENV{SOURCE_DATE_EPOCH}" "+%Y-%m-%d"
        OUTPUT_VARIABLE ONLY2FA_RELEASE_DATE
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE ONLY2FA_DATE_RESULT
        ERROR_QUIET
    )
    if(NOT ONLY2FA_DATE_RESULT EQUAL 0)
        set(ONLY2FA_RELEASE_DATE "")
    endif()
endif()
if(NOT ONLY2FA_RELEASE_DATE)
    find_program(GIT_EXECUTABLE git)
    if(GIT_EXECUTABLE)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${CMAKE_CURRENT_SOURCE_DIR}" log -1 --format=%cs
            OUTPUT_VARIABLE ONLY2FA_RELEASE_DATE
            OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE ONLY2FA_DATE_RESULT
            ERROR_QUIET
        )
        if(NOT ONLY2FA_DATE_RESULT EQUAL 0)
            set(ONLY2FA_RELEASE_DATE "")
        endif()
    endif()
endif()
if(NOT ONLY2FA_RELEASE_DATE MATCHES "^[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]$")
    message(FATAL_ERROR "ONLY2FA_RELEASE_DATE must be set to a date like 2026-12-18 (got '${ONLY2FA_RELEASE_DATE}')")
endif()

set(ONLY2FA_METAINFO "${CMAKE_CURRENT_BINARY_DIR}/net.cattlecloud.only2fa.metainfo.xml")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/data/net.cattlecloud.only2fa.metainfo.xml.in"
    "${ONLY2FA_METAINFO}"
    @ONLY
)

include(GNUInstallDirs)

find_package(PkgConfig REQUIRED)

pkg_check_modules(GTK4 REQUIRED IMPORTED_TARGET gtk4>=4.14)
pkg_check_modules(ADWAITA REQUIRED IMPORTED_TARGET libadwaita-1>=1.5)
pkg_check_modules(SECRET REQUIRED IMPORTED_TARGET libsecret-1>=0.20)
pkg_check_modules(GLIB REQUIRED IMPORTED_TARGET glib-2.0>=2.72 gio-2.0 gobject-2.0)
pkg_check_modules(PANGO REQUIRED IMPORTED_TARGET pangocairo)
pkg_check_modules(CRYPTO REQUIRED IMPORTED_TARGET libcrypto>=3.0)

find_program(GLIB_COMPILE_RESOURCES glib-compile-resources REQUIRED)

set(ONLY2FA_RESOURCE_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE
    ${CMAKE_CURRENT_SOURCE_DIR}/data/style.css
    ${CMAKE_CURRENT_SOURCE_DIR}/data/icons/scalable/actions/only2fa-key-symbolic.svg
    ${CMAKE_CURRENT_SOURCE_DIR}/data/icons/scalable/actions/only2fa-lock-symbolic.svg
    ${CMAKE_CURRENT_SOURCE_DIR}/data/icons/scalable/actions/only2fa-plus-symbolic.svg
    ${CMAKE_CURRENT_SOURCE_DIR}/data/icons/scalable/actions/only2fa-copy-symbolic.svg
    ${CMAKE_CURRENT_SOURCE_DIR}/data/icons/scalable/actions/only2fa-trash-symbolic.svg
    ${CMAKE_CURRENT_SOURCE_DIR}/data/icons/scalable/actions/only2fa-check-symbolic.svg
    ${CMAKE_CURRENT_SOURCE_DIR}/data/icons/scalable/actions/only2fa-menu-symbolic.svg
    ${CMAKE_CURRENT_SOURCE_DIR}/data/icons/scalable/apps/net.cattlecloud.only2fa.svg
)

set(ONLY2FA_RESOURCES_C ${CMAKE_CURRENT_BINARY_DIR}/only2fa-resources.c)
add_custom_command(
    OUTPUT ${ONLY2FA_RESOURCES_C}
    COMMAND ${GLIB_COMPILE_RESOURCES}
            --sourcedir=${CMAKE_CURRENT_SOURCE_DIR}
            --generate-source
            --target=${ONLY2FA_RESOURCES_C}
            ${CMAKE_CURRENT_SOURCE_DIR}/only2fa.gresource.xml
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/only2fa.gresource.xml ${ONLY2FA_RESOURCE_FILES}
    VERBATIM
)

add_library(only2fa-core STATIC
    src/core/account.cpp
    src/core/account_codec.cpp
    src/core/account_store.cpp
    src/core/base32.cpp
    src/core/otpauth.cpp
    src/core/totp.cpp
)
target_include_directories(only2fa-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(only2fa-core PUBLIC PkgConfig::GLIB PkgConfig::CRYPTO)

add_library(only2fa-storage STATIC
    src/storage/secret_service_backend.cpp
)
target_link_libraries(only2fa-storage PUBLIC only2fa-core PkgConfig::SECRET)

add_library(only2fa-ui STATIC
    src/ui/account_row.cpp
    src/ui/add_account_dialog.cpp
    src/ui/application.cpp
    src/ui/countdown_ring.cpp
    src/ui/main_window.cpp
)
target_link_libraries(only2fa-ui
    PUBLIC
        only2fa-core
        only2fa-storage
        PkgConfig::GTK4
        PkgConfig::ADWAITA
        PkgConfig::PANGO
)
target_compile_definitions(only2fa-ui PRIVATE ONLY2FA_VERSION="${ONLY2FA_VERSION}")

add_executable(only2fa
    src/main.cpp
    ${ONLY2FA_RESOURCES_C}
)
target_link_libraries(only2fa PRIVATE only2fa-ui)

install(TARGETS only2fa RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/net.cattlecloud.only2fa.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/icons/scalable/apps/net.cattlecloud.only2fa.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES "${ONLY2FA_METAINFO}"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

function(only2fa_enable_warnings target)
    target_compile_options(${target} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wnon-virtual-dtor
    )
    if(ONLY2FA_WERROR)
        target_compile_options(${target} PRIVATE -Werror)
    endif()
endfunction()

only2fa_enable_warnings(only2fa-core)
only2fa_enable_warnings(only2fa-storage)
only2fa_enable_warnings(only2fa-ui)

if(ONLY2FA_BUILD_TESTS)
    enable_testing()
    pkg_check_modules(GTEST REQUIRED IMPORTED_TARGET gtest_main)

    add_executable(only2fa-tests
        tests/account_store_test.cpp
        tests/account_test.cpp
        tests/base32_test.cpp
        tests/otpauth_test.cpp
        tests/totp_test.cpp
    )
    target_link_libraries(only2fa-tests PRIVATE only2fa-core PkgConfig::GTEST)
    only2fa_enable_warnings(only2fa-tests)
    add_test(NAME only2fa-core-tests COMMAND only2fa-tests)
endif()
