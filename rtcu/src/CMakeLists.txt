# C++
file(GLOB RTCU_SRCS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.[ch]pp)

# librtcu_static
add_library(librtcu_static STATIC ${RTCU_SRCS})
target_include_directories(librtcu_static PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_include_directories(librtcu_static SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
set_target_properties(librtcu_static PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
    POSITION_INDEPENDENT_CODE ON
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
    OUTPUT_NAME rtcu_static
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    EXPORT_COMPILE_COMMANDS ON)
target_compile_definitions(librtcu_static PRIVATE ${LLVM_DEFINITIONS})
target_compile_options(librtcu_static PRIVATE
    -Werror -Wall -Wextra -Wno-unused-parameter # Treat warning as error
    -fno-rtti -fno-strict-aliasing # Options for LLVM
    $<$<BOOL:${RTCU_ENABLE_GPROF}>:-pg>)
# Since we cannot modify CMake files of third-party libraries,
# we need to extract and combine all the object files manually.
set(THIRDPARTY_STATIC_LIBS LLVMAArch64CodeGen LLVMAArch64AsmParser LLVMAArch64Desc LLVMAArch64Disassembler LLVMAArch64Info LLVMAArch64Utils
    LLVMARMCodeGen LLVMARMAsmParser LLVMARMDesc LLVMARMDisassembler LLVMARMInfo LLVMARMUtils
    LLVMX86CodeGen LLVMX86AsmParser LLVMX86Desc LLVMX86Disassembler LLVMX86Info LLVMX86Utils
    LLVMDTUCodeGen LLVMDTUAsmParser LLVMDTUDesc LLVMDTUDisassembler LLVMDTUInfo
    LLVMRISCVCodeGen LLVMRISCVAsmParser LLVMRISCVDesc LLVMRISCVDisassembler LLVMRISCVInfo LLVMRISCVUtils
    LLVMDebugInfoDWARF LLVMSymbolize LLVMCFGuard LLVMAsmPrinter LLVMGlobalISel LLVMSelectionDAG LLVMMCDisassembler
    LLVMDebugInfoPDB LLVMCoroutines LLVMCoverage LLVMLTO LLVMObjCARCOpts LLVMPasses LLVMCodeGen LLVMTarget LLVMipo
    LLVMScalarOpts LLVMInstCombine LLVMVectorize LLVMBitWriter LLVMIRReader LLVMAsmParser LLVMLinker LLVMAggressiveInstCombine
    LLVMInstrumentation LLVMFrontendOpenMP LLVMTransformUtils LLVMAnalysis LLVMProfileData LLVMObject LLVMMCParser
    LLVMBitReader LLVMTextAPI clangRewrite clangLex clangBasic LLVMCore LLVMRemarks LLVMBitstreamReader LLVMMC LLVMBinaryFormat
    LLVMDebugInfoCodeView LLVMDebugInfoMSF LLVMOption LLVMSupport LLVMDemangle
    clangRewriteFrontend clangARCMigrate clangStaticAnalyzerFrontend clangStaticAnalyzerCheckers clangStaticAnalyzerCore
    clangCrossTU clangIndex clangFrontend clangDriver clangParse clangSerialization clangSema clangAnalysis clangASTMatchers
    clangEdit clangFormat clangToolingInclusions clangToolingCore clangAST clangFrontendTool clangCodeGen
    lldELF lldCommon)
foreach(THIRDPARTY_STATIC_LIB ${THIRDPARTY_STATIC_LIBS})
    get_property(LIB_LOCATION TARGET ${THIRDPARTY_STATIC_LIB} PROPERTY LOCATION)
    list(APPEND THIRDPARTY_STATIC_LIBS_FILES ${LIB_LOCATION})
endforeach()
list(APPEND THIRDPARTY_STATIC_LIBS_FILES ${CLANG_BINARY_LIB_DIR}/libz.a)
string (REPLACE ";" " " THIRDPARTY_STATIC_LIBS_FILES_STR "${THIRDPARTY_STATIC_LIBS_FILES}")
configure_file(create_static_lib.sh.in create_static_lib.sh USE_SOURCE_PERMISSIONS @ONLY)
add_custom_command(TARGET librtcu_static POST_BUILD
    COMMAND ${CMAKE_AR} -M <${CMAKE_CURRENT_SOURCE_DIR}/rtcu.mri
    COMMAND ${CMAKE_CURRENT_BINARY_DIR}/create_static_lib.sh
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# librtcu
add_library(librtcu SHARED ${RTCU_SRCS})
target_include_directories(librtcu PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_include_directories(librtcu SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
target_link_directories(librtcu PRIVATE ${CLANG_BINARY_LIB_DIR})
target_link_libraries(librtcu PRIVATE ${LLVM_LIBS} ${CLANG_LIBS})
set_target_properties(librtcu PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
    POSITION_INDEPENDENT_CODE ON
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    OUTPUT_NAME rtcu
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    INSTALL_RPATH $ORIGIN
    EXPORT_COMPILE_COMMANDS ON)
target_compile_definitions(librtcu PRIVATE ${LLVM_DEFINITIONS})
target_compile_options(librtcu PRIVATE
    -Werror -Wall -Wextra -Wno-unused-parameter # Treat warning as error
    -fno-rtti -fno-strict-aliasing # Options for LLVM
    $<$<BOOL:${RTCU_ENABLE_GPROF}>:-pg>)
target_link_options(librtcu PRIVATE
    -Wl,--exclude-libs,ALL # Exclude symbols from static libraries
    $<$<BOOL:${RTCU_ENABLE_GPROF}>:-pg>
    $<$<BOOL:${RTCU_ENABLE_STATIC_LINK_LIBCXX}>:-static-libstdc++ -static-libgcc>
    -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/rtcu.map)

# librtcu_test
# this target is only for test, not for release
add_library(librtcu_test SHARED ${RTCU_SRCS})
target_include_directories(librtcu_test PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_include_directories(librtcu_test SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
target_link_directories(librtcu_test PRIVATE ${CLANG_BINARY_LIB_DIR})
target_link_libraries(librtcu_test PRIVATE ${LLVM_LIBS} ${CLANG_LIBS})
set_target_properties(librtcu_test PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
    POSITION_INDEPENDENT_CODE ON
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    OUTPUT_NAME rtcu
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib/tests
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib/tests
    INSTALL_RPATH $ORIGIN
    EXPORT_COMPILE_COMMANDS ON)
target_compile_definitions(librtcu_test PRIVATE ${LLVM_DEFINITIONS})
target_compile_options(librtcu_test PRIVATE
    -Werror -Wall -Wextra -Wno-unused-parameter # Treat warning as error
    -fno-rtti -fno-strict-aliasing # Options for LLVM
    $<$<BOOL:${RTCU_ENABLE_GPROF}>:-pg>)
target_link_options(librtcu_test PRIVATE
    -Wl,--exclude-libs,ALL # Exclude symbols from static libraries
    $<$<BOOL:${RTCU_ENABLE_GPROF}>:-pg>
    $<$<BOOL:${RTCU_ENABLE_STATIC_LINK_LIBCXX}>:-static-libstdc++ -static-libgcc>
    -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/rtcu_test.map)

# Export header
include(GenerateExportHeader)
generate_export_header(librtcu BASE_NAME rtcu EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/include/rtcu_export.h)

# Install
include(GNUInstallDirs)

# install(TARGETS librtcu EXPORT ${PACKAGE_NAME}Targets
#     LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT c_${PACKAGE_NAME}
#     ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT c_${PACKAGE_NAME})
# install(TARGETS librtcu_static EXPORT ${PACKAGE_NAME}Targets
#     ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT c_${PACKAGE_NAME})
install(TARGETS librtcu_test
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/tests COMPONENT c_${PACKAGE_NAME}_internal
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}/tests COMPONENT c_${PACKAGE_NAME}_internal)
# install(DIRECTORY ${PROJECT_SOURCE_DIR}/include/ ${CMAKE_CURRENT_BINARY_DIR}/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR} COMPONENT c_${PACKAGE_NAME})
