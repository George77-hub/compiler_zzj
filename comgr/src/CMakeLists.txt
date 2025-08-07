# C++
file(GLOB TOPSCOMGR_SRCS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/time-stat/*.cpp)

configure_file(${PROJECT_SOURCE_DIR}/include/tops_comgr.h.in ${CMAKE_CURRENT_BINARY_DIR}/include/tops_comgr.h USE_SOURCE_PERMISSIONS @ONLY)

# libtops_comgr_obj
add_library(libtops_comgr_obj OBJECT ${TOPSCOMGR_SRCS})
target_include_directories(libtops_comgr_obj PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_include_directories(libtops_comgr_obj PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(libtops_comgr_obj SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
set_target_properties(libtops_comgr_obj PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
    POSITION_INDEPENDENT_CODE ON
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES)
target_compile_definitions(libtops_comgr_obj PRIVATE ${LLVM_DEFINITIONS})
target_compile_options(libtops_comgr_obj PRIVATE
    -Werror -Wall -Wextra -Wno-unused-parameter # Treat warning as error
    -fno-rtti -fno-strict-aliasing # Options for LLVM
    $<$<BOOL:${TOPSCOMGR_ENABLE_GPROF}>:-pg>)

target_compile_options(libtops_comgr_obj PRIVATE
    $<$<VERSION_GREATER_EQUAL:$<CXX_COMPILER_VERSION>,13>:-Wno-error=array-bounds>) # TODO: Fix the array bounds issue

# libtops_comgr_static
add_library(libtops_comgr_static STATIC $<TARGET_OBJECTS:libtops_comgr_obj>)
target_include_directories(libtops_comgr_static PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    $<INSTALL_INTERFACE:include>)
set_target_properties(libtops_comgr_static PROPERTIES
    OUTPUT_NAME tops_comgr_static
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    EXPORT_COMPILE_COMMANDS ON)# Since we cannot modify CMake files of third-party libraries,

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
string(REPLACE ";" " " THIRDPARTY_STATIC_LIBS_FILES_STR "${THIRDPARTY_STATIC_LIBS_FILES}")
configure_file(create_static_lib.sh.in create_static_lib.sh USE_SOURCE_PERMISSIONS @ONLY)
add_custom_command(TARGET libtops_comgr_static POST_BUILD
    COMMAND ${CMAKE_AR} -M <${CMAKE_CURRENT_SOURCE_DIR}/tops_comgr.mri
    COMMAND ${CMAKE_CURRENT_BINARY_DIR}/create_static_lib.sh
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# libtops_comgr
add_library(libtops_comgr SHARED $<TARGET_OBJECTS:libtops_comgr_obj>)
target_include_directories(libtops_comgr PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_link_directories(libtops_comgr PRIVATE ${CLANG_BINARY_LIB_DIR})
target_link_libraries(libtops_comgr PRIVATE ${LLD_LIBS} ${LLVM_LIBS} ${CLANG_LIBS})
set_target_properties(libtops_comgr PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    OUTPUT_NAME tops_comgr
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    INSTALL_RPATH $ORIGIN
    EXPORT_COMPILE_COMMANDS ON)
target_link_options(libtops_comgr PRIVATE
    -Wl,--exclude-libs,ALL # Exclude symbols from static libraries
    $<$<BOOL:${TOPSCOMGR_ENABLE_GPROF}>:-pg>
    $<$<BOOL:${TOPSCOMGR_ENABLE_STATIC_LINK_LIBCXX}>:-static-libstdc++ -static-libgcc>
    -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/tops_comgr.map # hidden symbol as much as possible
)

# Export header
include(GenerateExportHeader)
generate_export_header(libtops_comgr BASE_NAME tops_comgr EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/include/tops_comgr_export.h)

# Install
include(GNUInstallDirs)

# install(TARGETS libtops_comgr EXPORT ${PACKAGE_NAME}Targets
#     LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT c_${PACKAGE_NAME}
#     ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT c_${PACKAGE_NAME})
# install(TARGETS libtops_comgr_static EXPORT ${PACKAGE_NAME}Targets
#     ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT c_${PACKAGE_NAME})
# install(DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR} COMPONENT c_${PACKAGE_NAME})
