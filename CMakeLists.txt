cmake_minimum_required(VERSION 3.14)
project(vermell VERSION 1.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(VERMELL_HARDENING_FLAGS "-fstack-protector-strong -fstack-clash-protection -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=3 -fPIE")

set(CMAKE_CXX_FLAGS_DEBUG "-Wall -Wextra -pedantic -Wpedantic -Wnon-virtual-dtor -Wnull-dereference -Wstrict-overflow=5 -Wmissing-include-dirs -Wstrict-aliasing=2 -O3 -g -fsanitize=address,undefined ${VERMELL_HARDENING_FLAGS}")
set(CMAKE_CXX_FLAGS_RELEASE "-Wall -Wextra -pedantic -Wpedantic -Wnon-virtual-dtor -Wnull-dereference -Wstrict-overflow=5 -Wmissing-include-dirs -Wstrict-aliasing=2 -O3 ${VERMELL_HARDENING_FLAGS}")
set(CMAKE_EXE_LINKER_FLAGS_DEBUG "-pie -Wl,-z,relro,-z,now")
set(CMAKE_EXE_LINKER_FLAGS_RELEASE "-pie -Wl,-z,relro,-z,now")

file(GLOB_RECURSE SOURCES
        "${CMAKE_SOURCE_DIR}/sources/*.cpp"
)

file(GLOB_RECURSE HEADERS
        "${CMAKE_SOURCE_DIR}/include/vermell/*.h"
)
# Shared when -DBUILD_SHARED_LIBS=ON (Debian), static otherwise (GitHub CI default).
add_library(vermell ${SOURCES} ${HEADERS})
set_target_properties(vermell PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION 1
)
target_include_directories(vermell PUBLIC "${CMAKE_SOURCE_DIR}/include")

option(TESTING "Enable testing" OFF)
if (TESTING)

    enable_testing()
    add_executable(main tests/test_cases.cpp tests/cookie_tests.cpp tests/base64url_tests.cpp)
    target_link_libraries(
            main
            vermell
    )

    find_package(GTest REQUIRED)
    message(STATUS "using local GTest: in case of error verify your installation")

    target_link_libraries(main GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(main)

    find_package(CURL REQUIRED)
    message(STATUS "using local curl: in case of error with .so.4 verify with `curl --version`")

    target_link_libraries(main CURL::libcurl)

    # Compile-fail checks: taking a view from a temporary param_box must be
    # rejected with the static_assert message (it would dangle otherwise).
    foreach (view_type IN ITEMS "std::string_view" "const char*")
        string(MAKE_C_IDENTIFIER "${view_type}" view_id)
        set(snippet "${CMAKE_BINARY_DIR}/compile_fail/param_box_${view_id}.cpp")
        file(WRITE "${snippet}"
             "#include \"vermell/request/parameters.hpp\"\n"
             "int main() { auto v = param_box(\"id\", \"42\").as<${view_type}>(); return static_cast<int>(sizeof v); }\n")
        add_test(NAME param_box_rejects_temporary_${view_id}
                 COMMAND ${CMAKE_CXX_COMPILER} -std=c++20 -fsyntax-only
                         -I${PROJECT_SOURCE_DIR}/include "${snippet}")
        set_tests_properties(param_box_rejects_temporary_${view_id} PROPERTIES
                             PASS_REGULAR_EXPRESSION "on a temporary box would")
    endforeach ()

endif ()

option(VERMELL_TLS "Build the vermell_tls target (requires OpenSSL 3.5 or newer)" OFF)
if (VERMELL_TLS)
    find_package(OpenSSL 3.5 REQUIRED COMPONENTS SSL Crypto)
    # Older FindOpenSSL modules cannot parse 3.x headers and leave the version empty, which passes the check above.
    if (NOT OPENSSL_VERSION OR OPENSSL_VERSION VERSION_LESS 3.5)
        message(FATAL_ERROR "VERMELL_TLS requires OpenSSL 3.5 or newer (detected: '${OPENSSL_VERSION}')")
    endif ()
    # Sources live outside sources/ so the core library never compiles or links OpenSSL.
    # The public headers of vermell_tls do not include OpenSSL either.
    add_library(vermell_tls tls/jwt.cpp)
    target_link_libraries(vermell_tls PUBLIC vermell PRIVATE OpenSSL::Crypto)

    if (TESTING)
        add_executable(tls_tests tests/tls_capabilities_tests.cpp tests/jwt_tests.cpp)
        target_link_libraries(tls_tests PRIVATE vermell_tls OpenSSL::SSL OpenSSL::Crypto GTest::gtest_main)
        gtest_discover_tests(tls_tests)
    endif ()
endif ()

option(VERMELL_FUZZ "Build the libFuzzer harnesses for the parsers" OFF)
if(VERMELL_FUZZ)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "VERMELL_FUZZ requires Clang (libFuzzer)")
    endif()
    foreach(fuzzer message json multipart cookie base64url)
        add_executable(fuzz_${fuzzer} tests/fuzz/${fuzzer}_fuzz.cpp)
        target_include_directories(fuzz_${fuzzer} PRIVATE "${CMAKE_SOURCE_DIR}/include")
        target_compile_options(fuzz_${fuzzer} PRIVATE -fsanitize=fuzzer,address,undefined)
        target_link_options(fuzz_${fuzzer} PRIVATE -fsanitize=fuzzer,address,undefined)
    endforeach()
    if(VERMELL_TLS)
        # Built from source (not linked to vermell_tls) so the JWT code carries the coverage instrumentation.
        add_executable(fuzz_jwt tests/fuzz/jwt_fuzz.cpp tls/jwt.cpp)
        target_include_directories(fuzz_jwt PRIVATE "${CMAKE_SOURCE_DIR}/include")
        target_link_libraries(fuzz_jwt PRIVATE OpenSSL::Crypto)
        target_compile_options(fuzz_jwt PRIVATE -fsanitize=fuzzer,address,undefined)
        target_link_options(fuzz_jwt PRIVATE -fsanitize=fuzzer,address,undefined)
    endif()
endif()

include(GNUInstallDirs)
install(TARGETS vermell
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
# jwt.hpp needs vermell_tls, which is not packaged yet: do not ship a header nothing can link.
install(DIRECTORY "${CMAKE_SOURCE_DIR}/include/vermell" DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        PATTERN "jwt.hpp" EXCLUDE)
install(FILES "${CMAKE_SOURCE_DIR}/README.md" DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/doc/vermell)


if(NOT TARGET uninstall AND EXISTS "${CMAKE_SOURCE_DIR}/cmake/uninstall.cmake.in")
    configure_file(
        "${CMAKE_SOURCE_DIR}/cmake/uninstall.cmake.in"
        "${CMAKE_BINARY_DIR}/uninstall.cmake"
        IMMEDIATE @ONLY
    )
    add_custom_target(uninstall
        COMMAND ${CMAKE_COMMAND} -P "${CMAKE_BINARY_DIR}/uninstall.cmake"
    )
endif()

set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_NAME "libvermell")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}" CACHE STRING "Version of the generated package (overridable with -DCPACK_PACKAGE_VERSION=...)")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "User-friendly and compact C++20 Web Framework")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/vermellcc/vermell")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Kevin Bohorquez - kevin@bohorquez.cc")
set(CPACK_DEBIAN_PACKAGE_SECTION "devel")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")
include(CPack)
