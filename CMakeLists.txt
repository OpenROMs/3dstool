cmake_minimum_required(VERSION 3.16)
project(3dstool VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(MBEDTLS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/mbedtls")
set(MBEDTLS_SOURCES
  aes.c aesni.c asn1parse.c asn1write.c base64.c bignum.c ctr_drbg.c
  entropy.c entropy_poll.c error.c hmac_drbg.c md.c md5.c md_wrap.c oid.c
  padlock.c platform.c platform_util.c ripemd160.c rsa.c rsa_internal.c
  sha1.c sha256.c sha512.c timing.c version.c version_features.c)
list(TRANSFORM MBEDTLS_SOURCES PREPEND "${MBEDTLS_DIR}/src/")

add_library(mbedtls STATIC ${MBEDTLS_SOURCES})
target_include_directories(mbedtls PUBLIC "${MBEDTLS_DIR}/include")
target_compile_definitions(mbedtls PRIVATE MBEDTLS_CONFIG_FILE="mbedtls/config.h")
if(WIN32)
  target_compile_definitions(mbedtls PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

set(YAML_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/libyaml")
set(YAML_SOURCES
  api.c dumper.c emitter.c loader.c parser.c reader.c scanner.c writer.c)
list(TRANSFORM YAML_SOURCES PREPEND "${YAML_DIR}/src/")

add_library(yaml STATIC ${YAML_SOURCES})
target_include_directories(yaml PUBLIC "${YAML_DIR}/include")
if(WIN32)
  target_compile_definitions(yaml PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

add_executable(3dstool
  src/main.cpp
  src/common.cpp
  src/crypto.cpp
  src/cmd_info.cpp
  src/cmd_extract.cpp
  src/cmd_verify.cpp
  src/cmd_build.cpp
  src/readers/detect.cpp
  src/readers/ncch.cpp
  src/readers/ncsd.cpp
  src/readers/exefs.cpp
  src/readers/romfs.cpp
  src/readers/cia.cpp
  src/readers/tmd.cpp
  src/readers/tik.cpp
  src/readers/firm.cpp
  src/writers/exefs_builder.cpp
  src/writers/romfs_builder.cpp
  src/writers/ncch_builder.cpp
  src/writers/ncsd_builder.cpp
  src/writers/cia_builder.cpp
  src/writers/rsf.cpp)

target_include_directories(3dstool PRIVATE include src)
target_link_libraries(3dstool PRIVATE mbedtls yaml)

if(MSVC)
  target_compile_options(3dstool PRIVATE /W4)
else()
  target_compile_options(3dstool PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

include(CTest)
if(BUILD_TESTING)
  add_executable(test_common tests/test_common.cpp src/common.cpp src/crypto.cpp)
  target_include_directories(test_common PRIVATE include src)
  target_link_libraries(test_common PRIVATE mbedtls)
  if(MSVC)
    target_compile_options(test_common PRIVATE /W4)
  else()
    target_compile_options(test_common PRIVATE -Wall -Wextra -Wno-unused-parameter)
  endif()
  add_test(NAME 3dstool_common COMMAND test_common)

  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    add_test(NAME 3dstool_synthetic
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_3dstool.py
              $<TARGET_FILE:3dstool>)
  endif()
endif()
