#######################################################
##############      kernel_rt_clang11     #############
#######################################################
list(APPEND _internal_headers "tops/nn.h")
list(APPEND _internal_headers "tops/reduction.h")
list(APPEND _internal_headers "tops/elemwise.h")
list(APPEND _internal_headers "tops/reduction_local.h")
list(APPEND _internal_headers "tops/elemwise_local.h")
list(APPEND _internal_headers "tops/nn")
string(JOIN "|" _internal_headers_regex ${_internal_headers})

set(LLVM_VERSION_CAPS "11.0.0")


file(COPY ${CAPS_BINARY_DIR}/device_libs/kernel_rt_clang11/bitcode/
  DESTINATION ${_factor_backend_pkg}/lib/krt
  FILES_MATCHING
  PATTERN "*.bc"
  PATTERN "*.a")

file(COPY ${CAPS_BINARY_DIR}/device_libs/kernel_rt_clang11/include/krt
        DESTINATION ${_factor_backend_pkg}/lib/clang/${LLVM_VERSION_CAPS}/include)
file(COPY ${CAPS_BINARY_DIR}/device_libs/kernel_rt_clang11/include/libtopscxx/tops
        DESTINATION ${_factor_backend_pkg}/include
        REGEX "${_internal_headers_regex}" EXCLUDE)
file(COPY ${CAPS_BINARY_DIR}/device_libs/kernel_rt_clang11/include/libtopscxx/tops_wrappers
        DESTINATION ${_factor_backend_pkg}/include)
file(COPY ${CAPS_BINARY_DIR}/device_libs/kernel_rt_clang11/kernel_interface
        DESTINATION ${_factor_backend_pkg}/include)
file(COPY ${CAPS_BINARY_DIR}/device_libs/kernel_rt_clang11/bitcode_factor/
        DESTINATION ${_factor_backend_pkg}/lib/krt_factor
        FILES_MATCHING
        PATTERN "*.bc"
        PATTERN "*.a")
#######################################################
##############           topscc           #############
#######################################################
file(COPY ${CMAKE_CURRENT_LIST_DIR}/TopsCC-NOTICE DESTINATION ${_factor_backend_pkg}/bin)
configure_file(
  ${CMAKE_CURRENT_LIST_DIR}/topscc.in
  ${CLANG11_BINARY_DIR}/bin/topscc
  @ONLY)
file(COPY ${CLANG11_BINARY_DIR}/bin/topscc DESTINATION ${_factor_backend_pkg}/bin)

# ######################################################
# ################   INSTALL LLVM      #################
# ######################################################
# LLVM
# excutables
set(_LLVM_BIN_DIR "${CLANG11_BINARY_DIR}/bin")
set(_LLVM_PROGRAMS clang)                           # bin/clang
list(APPEND _LLVM_PROGRAMS clang-offload-bundler)   # bin/clang-offload-bundler
list(APPEND _LLVM_PROGRAMS clang-offload-wrapper)   # bin/clang-offload-wrapper
list(APPEND _LLVM_PROGRAMS FileCheck)               # bin/FileCheck
list(APPEND _LLVM_PROGRAMS llc)                     # bin/llc
list(APPEND _LLVM_PROGRAMS llvm-ar)                 # bin/llvm-ar
list(APPEND _LLVM_PROGRAMS llvm-as)                 # bin/llvm-as
list(APPEND _LLVM_PROGRAMS llvm-config)             # bin/llvm-config
list(APPEND _LLVM_PROGRAMS llvm-dis)                # bin/llvm-dis
list(APPEND _LLVM_PROGRAMS llvm-mc)                 # bin/llvm-mc
list(APPEND _LLVM_PROGRAMS llvm-link)               # bin/llvm-link
list(APPEND _LLVM_PROGRAMS llvm-objcopy)            # bin/llvm-objcopy
list(APPEND _LLVM_PROGRAMS llvm-objdump)            # bin/llvm-objdump
list(APPEND _LLVM_PROGRAMS llvm-readobj)            # bin/llvm-readobj
list(APPEND _LLVM_PROGRAMS llvm-size)               # bin/llvm-size
list(APPEND _LLVM_PROGRAMS opt)                     # bin/opt
list(APPEND _LLVM_PROGRAMS llvm-rostrip)            # bin/llvm-rostrip
#list(APPEND _LLVM_PROGRAMS clangd)                  # bin/clangd
# symbol links
list(APPEND _LLVM_PROGRAMS "clang-11")       # bin/clang-11
list(APPEND _LLVM_PROGRAMS "clang++")       # bin/clang-11
list(APPEND _LLVM_PROGRAMS "clang-cpp")     # bin/clang-11
list(APPEND _LLVM_PROGRAMS "ld.lld")        # bin/lld
list(APPEND _LLVM_PROGRAMS "llvm-readelf")  # bin/llvm-readobj
list(APPEND _LLVM_PROGRAMS "llvm-lit")      # bin/llvm-lit
list(APPEND _LLVM_PROGRAMS "llvm-ranlib")   # bin/llvm-ranlib

list(APPEND _LLVM_PROGRAMS lld)           # bin/lld
list(APPEND _LLVM_PROGRAMS "ld64.lld")    # bin/lld
list(APPEND _LLVM_PROGRAMS "lld-link")    # bin/lld
list(APPEND _LLVM_PROGRAMS lli)           # bin/lli

foreach(_program ${_LLVM_PROGRAMS})
    file(COPY ${_LLVM_BIN_DIR}/${_program} DESTINATION ${_factor_backend_pkg}/bin)
endforeach()

# LLVM LIBS
file(COPY "${CLANG11_BINARY_DIR}/lib/clang" DESTINATION ${_factor_backend_pkg}/lib)
file(COPY "${CLANG11_BINARY_DIR}/lib/DTU"   DESTINATION ${_factor_backend_pkg}/lib)
file(COPY "${CLANG11_BINARY_DIR}/lib/gcu"   DESTINATION ${_factor_backend_pkg}/lib)
file(COPY "${CLANG11_BINARY_DIR}/lib/ISA20" DESTINATION ${_factor_backend_pkg}/lib)
file(COPY "${CLANG11_BINARY_DIR}/lib/ISA21" DESTINATION ${_factor_backend_pkg}/lib)
file(COPY "${CLANG11_BINARY_DIR}/lib/ISA30" DESTINATION ${_factor_backend_pkg}/lib)
file(COPY "${CLANG11_BINARY_DIR}/lib/cmake" DESTINATION ${_factor_backend_pkg}/lib)
