cmake_minimum_required(VERSION 3.21)

project(factor_backend VERSION ${CMAKE_PROJECT_VERSION})

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Set cmake policy CMP0116 to OLD for LLVM build
set(CMAKE_POLICY_DEFAULT_CMP0116 OLD)

# ######################################################
# ############# INSTALL/OUTPUT DIRECTORY  ##############
# ######################################################
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
  set(CMAKE_INSTALL_PREFIX "${CMAKE_BINARY_DIR}/${OUTPUT_DIR}")
endif()

message(STATUS "factor_backend version: ${CMAKE_PROJECT_VERSION}")

set(_factor_backend_pkg ${CMAKE_CURRENT_BINARY_DIR}/factor_backend)
file(MAKE_DIRECTORY 
    ${_factor_backend_pkg}
)

#######################################################
##############      kernel_rt_clang11     #############
#######################################################
file(GLOB_RECURSE kernel_srcs "${CMAKE_CURRENT_SOURCE_DIR}/../../device_libs/kernel_rt/*")
message("CLANG11_NATIVE_BINARY_11_DIR is ${CLANG11_NATIVE_BINARY_DIR}")
if(PROJECT_GIT_URL)
    # limit the number of parallel jobs to avoid OOM in gongfeng
    dtu_file_gen(
        NAME kernel_rt_clang11
        SRCS ${kernel_srcs}
        OUTS ${CMAKE_BINARY_DIR}/device_libs/kernel_rt_clang11/CMakeCache.txt
            ${CMAKE_BINARY_DIR}/device_libs/kernel_rt_clang11/build.ninja
        GEN_COMMANDS
            COMMAND ${CMAKE_COMMAND} -S ${CMAKE_CURRENT_SOURCE_DIR}/../../device_libs/kernel_rt -B ${CMAKE_BINARY_DIR}/device_libs/kernel_rt_clang11 -G ${CMAKE_GENERATOR} -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE} -DTOPSCC=OFF -DCLANG_NATIVE_BINARY_DIR=${CLANG11_NATIVE_BINARY_DIR} -DPROJECT_GIT_URL=${PROJECT_GIT_URL} -DDISABLE_CCACHE=${DISABLE_CCACHE} -DENABLE_SCCACHE=${ENABLE_SCCACHE} -DICMAKE_GIT_TAG=${ICMAKE_GIT_TAG} -DFOR_FACTOR=ON 
            COMMAND  ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR}/device_libs/kernel_rt_clang11 -j2
    )
else()
    dtu_file_gen(
        NAME kernel_rt_clang11
        SRCS ${kernel_srcs}
        OUTS ${CMAKE_BINARY_DIR}/device_libs/kernel_rt_clang11/CMakeCache.txt
            ${CMAKE_BINARY_DIR}/device_libs/kernel_rt_clang11/build.ninja
        GEN_COMMANDS
            COMMAND ${CMAKE_COMMAND} -S ${CMAKE_CURRENT_SOURCE_DIR}/../../device_libs/kernel_rt -B ${CMAKE_BINARY_DIR}/device_libs/kernel_rt_clang11 -G ${CMAKE_GENERATOR} -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE} -DTOPSCC=OFF -DCLANG_NATIVE_BINARY_DIR=${CLANG11_NATIVE_BINARY_DIR} -DPROJECT_GIT_URL=${PROJECT_GIT_URL} -DDISABLE_CCACHE=${DISABLE_CCACHE} -DENABLE_SCCACHE=${ENABLE_SCCACHE} -DICMAKE_GIT_TAG=${ICMAKE_GIT_TAG} -DFOR_FACTOR=ON 
            COMMAND  ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR}/device_libs/kernel_rt_clang11
    )
endif()

######################################################
#############       PACKAGE TAR         ##############
######################################################
set(factor_backend_tar_name TopsFactorBackend_${CMAKE_PROJECT_VERSION}_${CMAKE_SYSTEM_PROCESSOR}.tar.gz)
add_custom_target(install_factor_backend_pkg
    COMMAND ${CMAKE_COMMAND} -DCAPS_BINARY_DIR=${CMAKE_BINARY_DIR} -D_factor_backend_pkg=${_factor_backend_pkg} -DCLANG11_BINARY_DIR=${CLANG11_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/pkg_install.cmake
    COMMENT "Running pkg_install CMake script"
)
add_dependencies(install_factor_backend_pkg kernel_rt_clang11)

add_custom_target(package_factor_backend_pkg
    COMMAND tar -czf ${factor_backend_tar_name} factor_backend
    COMMAND ${CMAKE_COMMAND} -E copy ${factor_backend_tar_name} ${CMAKE_INSTALL_PREFIX}
    COMMENT "Packaging and copying ${factor_backend_tar_name} to ${CMAKE_INSTALL_PREFIX}"
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
add_dependencies(package_factor_backend_pkg install_factor_backend_pkg)

add_dependencies(package_all package_factor_backend_pkg)
add_dependencies(package_all_deb package_factor_backend_pkg)
