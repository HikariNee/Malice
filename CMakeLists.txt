cmake_minimum_required(VERSION 4.0)
include(FetchContent)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
project(
  malice
  VERSION 1.0
  LANGUAGES CXX
)

find_package(PkgConfig REQUIRED)
find_package(uriparser REQUIRED)
pkg_check_modules(LIBUV REQUIRED IMPORTED_TARGET libuv)

set(UVW_USE_LIBCPP FALSE)
FetchContent_Declare(
  uvw
  GIT_REPOSITORY https://github.com/skypjack/uvw/
  GIT_TAG 250d95a53a602e5b2bb35e0ad33bfcbdfaf20774
)

FetchContent_MakeAvailable(uvw)

FetchContent_Declare(
  wolfssl
  GIT_REPOSITORY https://github.com/wolfSSL/wolfssl
  GIT_TAG 3c5eead44904df64e6a5a1f4ebdce377d35a849a
)

set(WOLFSSL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WOLFSSL_CRYPT_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(wolfssl)

add_executable(mc src/main.cpp)
target_include_directories(mc PRIVATE ${LIBUV_INCLUDE_DIRS})
target_link_libraries(mc PRIVATE uvw::uvw PkgConfig::LIBUV uriparser::uriparser wolfssl::wolfssl)
target_link_options(mc PRIVATE "-fuse-ld=wild")
