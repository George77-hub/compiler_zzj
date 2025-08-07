# Default package version
cmake_minimum_required(VERSION 3.18)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/infra.cmake)
endif()

# CMake project info and config
project(tops_comgr LANGUAGES CXX VERSION ${CMAKE_PROJECT_VERSION})
include_guard(GLOBAL)
set(tops_comgr_NAME "${PROJECT_NAME}")

if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    option(TOPSCOMGR_ENABLE_GPROF "enable gprof options in compile and link" ON)
    option(TOPSCOMGR_ENABLE_STATIC_LINK_LIBCXX "enable static link C++ standand library" OFF)
else()
    include(CMakeDependentOption)
    cmake_dependent_option(TOPSCOMGR_ENABLE_GPROF "enable gprof options in compile and link" ON "CAPS_ENABLE_GPROF" OFF)
    cmake_dependent_option(TOPSCOMGR_ENABLE_STATIC_LINK_LIBCXX "enable static link C++ standand library" ON "CAPS_ENABLE_STATIC_LINK_LIBCXX" OFF)
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build.")
endif()

if(DEFINED ENV{TOPSCOMGR_NATIVE_INSTALL_DIR})
    set(CMAKE_INSTALL_PREFIX $ENV{TOPSCOMGR_NATIVE_INSTALL_DIR})
endif()

# i cmake config
include(global)

llvm_map_components_to_libnames(LLVM_LIBS ${LLVM_TARGETS_TO_BUILD} DebugInfoDWARF Symbolize)
set(CLANG_LIBS clangFrontendTool)
set(LLD_LIBS lldELF lldCommon)

# ipackage setting
if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(PACKAGE_NAME tops_comgr)
    set(IPACKAGE_NAME ${PACKAGE_NAME})
    set(IPACKAGE_INSTALL_COMPONENT_NAME c_${IPACKAGE_NAME})
    set(IPACKAGE_DESCRIPTION "Library to provide support functions\nfor TOPS code objects.")
    set(IPACKAGE_PREFIX "/opt/tops")
    set(CPACK_PACKAGE_VERSION ${CMAKE_PROJECT_VERSION})
    
    include(ipackage)
    add_dependencies(tops_comgr_package_depends libtops_comgr libtops_comgr_static)
else()
    set(PACKAGE_NAME topsruntime)
endif()

add_subdirectory(src)
