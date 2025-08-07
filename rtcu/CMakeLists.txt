# Default package version
cmake_minimum_required(VERSION 3.18)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/infra.cmake)
endif()

# CMake project info and config
project(rtcu LANGUAGES CXX VERSION ${CMAKE_PROJECT_VERSION})
include_guard(GLOBAL)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    option(RTCU_ENABLE_GPROF "enable gprof options in compile and link" ON)
    option(RTCU_ENABLE_STATIC_LINK_LIBCXX "enable static link C++ standand library" OFF )
    option(RTCU_ENABLE_TESTING "enable rtcu testing." ON)
    option(RTCU_ENABLE_STATIC_TEST "enable static link of rtcu for tests" OFF)
else()
    include(CMakeDependentOption)
    cmake_dependent_option(RTCU_ENABLE_GPROF "enable gprof options in compile and link" ON "CAPS_ENABLE_GPROF" OFF)
    cmake_dependent_option(RTCU_ENABLE_STATIC_LINK_LIBCXX "enable static link C++ standand library" ON "CAPS_ENABLE_STATIC_LINK_LIBCXX" OFF)
    cmake_dependent_option(RTCU_ENABLE_TESTING "enable rtcu testing." ON "CAPS_ENABLE_TESTING" OFF)
    cmake_dependent_option(RTCU_ENABLE_STATIC_TEST "enable static link of rtcu for tests" ON "CAPS_ENABLE_STATIC_TEST" OFF)
endif()
option(RTCU_ENABLE_TEST_DEBUG "Enable Test Debug Flag" FALSE)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build.")
endif()

if(DEFINED ENV{RTCU_NATIVE_INSTALL_DIR})
    set(CMAKE_INSTALL_PREFIX $ENV{RTCU_NATIVE_INSTALL_DIR})
endif()

# i cmake config
include(global)

# Thired party Dependence
llvm_map_components_to_libnames(LLVM_LIBS ${LLVM_TARGETS_TO_BUILD} DebugInfoDWARF Symbolize)
set(CLANG_LIBS clangFrontendTool)
include(gtest)

# ipackage setting
if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(PACKAGE_NAME rtcu)
    set(IPACKAGE_NAME ${PACKAGE_NAME})
    set(IPACKAGE_INSTALL_COMPONENT_NAME c_${IPACKAGE_NAME})
    set(IPACKAGE_DESCRIPTION "Library to provide support functions\nfor ROCm code objects.")
    set(IPACKAGE_PREFIX "/opt/tops")
    set(CPACK_PACKAGE_VERSION ${CMAKE_PROJECT_VERSION})

    include(ipackage)
    add_dependencies(rtcu_package_depends librtcu librtcu_static)
else()
    set(PACKAGE_NAME topsruntime)
endif()

add_subdirectory(src)
if(RTCU_ENABLE_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
add_subdirectory(docs)
