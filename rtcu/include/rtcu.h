/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

/**
 * @file      rtcu.h
 * @brief     Defines the API signatures for Runtime Compiling Utilities.
 * This file can be compiled with a standard compiler.
 * @date      Fri Apr 28 10:18:29 2023
 * @author    ShengGe.Ding
 *
 * This module
 */

#ifndef __RTCU_H__
#define __RTCU_H__

#include <stdint.h>
#include <stdlib.h>

#include "rtcu_export.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#define RTCU_API RTCU_EXPORT

#pragma pack(push, 1)

/**
 * @enum rtcu_toolchain_target_t
 * Target architectures for the RTCU.
 */
typedef enum {
  RTCU_TOOLCHAIN_TARGET_UNDEF = 0x0,   /**< Undefined */
  RTCU_TOOLCHAIN_TARGET_PAVO = 0x1,    /**< Pavo/T20/T21 */
  RTCU_TOOLCHAIN_TARGET_DORADO = 0x2,  /**< Dorado/X/I20/I21 */
  RTCU_TOOLCHAIN_TARGET_SCORPIO = 0x3, /**< Scorpio */
  RTCU_TOOLCHAIN_TARGET_LIBRA = 0x4, /**< Libra */
  RTCU_TOOLCHAIN_TARGET_DRACO = 0x5, /**< Draco */
  RTCU_TOOLCHAIN_TARGET_LAST =
      RTCU_TOOLCHAIN_TARGET_DRACO /**< Last valid target */
} rtcu_toolchain_target_t;

/**
 * @enum rtcu_data_kind_t
 * Kinds of rtcu_data_t objects.
 */
typedef enum {
  RTCU_DATA_KIND_UNDEF = 0x0,                 /**< Undefined */
  RTCU_DATA_KIND_HEADER,                      /**< C/C++ header file*/
  RTCU_DATA_KIND_SOURCE,                      /**< C/C++ source file */
  RTCU_DATA_KIND_BC,                          /**< LLVM bitcode file */
  RTCU_DATA_KIND_RELOCATABLE,                 /**< Relocatable ELF64 file */
  RTCU_DATA_KIND_EXECUTABLE,                  /**< Executable ELF64 file */
  RTCU_DATA_KIND_FATBIN,                      /**< Fat binary file */
  RTCU_DATA_KIND_LAST = RTCU_DATA_KIND_FATBIN /**< Last valid kind */
} rtcu_data_kind_t;

/**
 * @enum rtcu_status_t
 * Status codes returned by the API.
 */
typedef enum {
  RTCU_STATUS_SUCCESS = 0x0,
  RTCU_STATUS_ERROR = 0x1,
  RTCU_STATUS_INVALID_ARGUMENT = 0x2,
  RTCU_STATUS_OUT_OF_RESOURCES = 0x3,
} rtcu_status_t;

/**
 * @struct rtcu_segment_info_t
 * Information about a segment in an rtcu_executable_t object.
 */
typedef struct rtcu_segment_info {
  uint16_t index;  /**< Index of this segment in executable */
  uint64_t vaddr;  /**< Virtual address of segment to be loaded */
  uint64_t offset; /**< Offset in bytes of segment in executable data buffer */
  uint64_t mem_size;   /**< Size of segment in memory */
  uint64_t img_size;   /**< Size of segment in executable data buffer */
  const uint8_t *data; /**< Pointer to segment data in executable data buffer */
} rtcu_segment_info_t;

/**
 * @struct rtcu_section_info_t
 * Information about a section in an rtcu_executable_t object.
 */
typedef struct rtcu_section_info {
  const char *name; /**< Name of section */
  uint16_t index;   /**< Index of section in executable */
  uint64_t addr;    /**< Address of section in memory to be loaded */
  uint64_t size;    /**< Size in bytes of section */
  uint64_t offset;  /**< Offset in bytes of section in executable data buffer */
  uint64_t align;   /**< Alignment of section */
  const uint8_t *data; /**< Pointer to section data in executable data buffer */
  bool is_text;        /**< True if section is .text */
  bool is_data;        /**< True if section is .data */
} rtcu_section_info_t;

/**
 * @struct rtcu_symbol_info_t
 * Information about a symbol in an rtcu_executable_t object.
 */
typedef struct rtcu_symbol_info {
  const char *name;                   /**< Name of symbol */
  const rtcu_section_info_t *section; /**< Information of section in which
                                         symbol is defined */
  uint64_t value;                     /**< Value of symbol */
  uint64_t address;                   /**< Address of symbol in memory */
  uint64_t size;                      /**< Size of symbol */
  bool is_kernel;     /**< True if symbol is a kernel function */
  bool is_variable;   /**< True if symbol is a variable */
  bool is_definition; /**< True if symbol is definition, otherwise it is
                         declaration */
} rtcu_symbol_info_t;

/**
 * @struct rtcu_relocation_info_t
 * Information about a relocation in an rtcu_executable_t object.
 */
typedef struct rtcu_relocation_info {
  const rtcu_symbol_info_t *symbol; /**< Symbol to be relocated */
  uint64_t offset;                  /**< Offset in bytes of relocation in
                                       executable */
  int64_t addend;                   /**< Addend of relocation */
  bool is_addr16;    /**< True if relocation type is R_DTU_ADDR16_HI,
                        R_DTU_ADDR16_HI_H or R_DTU_ADDR_LO_H */
  bool is_addr16_lo; /**< True if relocation type is R_DTU_ADDR16_LO */
  bool is_addr32;    /**< True if relocation type is R_DTU_ADDR32 */
  bool is_addr64;    /**< True if relocation type is R_DTU_ADDR64 */
} rtcu_relocation_info_t;

/**
 * @struct rtcu_argument_info_t
 * Information about an argument in an rtcu_kernel_t object.
 */
typedef struct rtcu_argument_info {
  const char *name; /**< Name of argument */
  uint32_t size;    /**< Size of argument */
  uint32_t offset;  /**< Offset in bytes of argument */
  bool is_buffer;   /**< True if argument is ValueKind::GlobalBuffer,
                       otherwise it is ValueKind::ByValue*/
} rtcu_argument_info_t;

#pragma pack(pop)

/**
 * @typedef rtcu_data_t
 * Handle of data object.
 */
typedef struct rtcu_data *rtcu_data_t;

/**
 * @typedef rtcu_toolchain_t
 * Handle of toolchain object.
 */
typedef struct rtcu_toolchain *rtcu_toolchain_t;

/**
 * @typedef rtcu_executable_t
 * Handle of executable object.
 */
typedef struct rtcu_executable *rtcu_executable_t;

/**
 * @typedef rtcu_kernel_t
 * Handle of kernel object.
 */
typedef struct rtcu_kernel *rtcu_kernel_t;

/**
 * @defgroup Data
 * Data object related functions.
 * @{
 */

/**
 * @brief Initialize a handle of data object from a buffer.
 * @details Description
 * @param[inout] data Pointer to handle to be initialized.
 * @param[in] name The name of the data object (like a filename).
 * @param[in] bytes Pointer to buffer containing data.
 * @param[in] size Size of buffer in bytes. If size is 0 (user does not know),
 then the size is determined by strlen(bytes) or data kind.
 * @param[in] kind Kind of data object. @see rtcu_data_kind_t
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_data_init(rtcu_data_t *data, const char *name,
                                      const char *bytes, size_t size,
                                      rtcu_data_kind_t kind);

/**
 * @brief Initialize a handle of data object from a file.
 * @details Description
 * @param[inout] data Pointer to handle to be initialized.
 * @param[in] name The name of the data object (like a filename).
 * @param[in] path Path to file containing data.
 * @param[in] kind Kind of data object. @see rtcu_data_kind_t
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_data_init_from_file(rtcu_data_t *data,
                                                const char *name,
                                                const char *path,
                                                rtcu_data_kind_t kind);

/**
 * @brief Finalize a handle of data object.
 * @details Description
 * @param[in] data Handle of data object to be finalized.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_data_fini(rtcu_data_t data);

/**
 * @brief Dump data object to a file.
 * @details Description
 * @param[in] data Handle of data object to be dumped.
 * @param[in] path Path to file to be dumped.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_data_dump(rtcu_data_t data, const char *path);

/**
 * @brief Get pointer the buffer in memory of a data object.
 * @details Description
 * @param[in] data Handle of data object.
 * @param[out] bytes Const pointer to pointer of buffer containing data.
 * @param[out] size Pointer to size of buffer in bytes.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_data_get_buffer(rtcu_data_t data,
                                            const char **bytes, size_t *size);

/**
 * @}
 */

/**
 * @defgroup ToolChain
 * Toolchain object related functions.
 * @{
 */

/**
 * @brief Initialize a handle of toolchain object.
 * @details Description
 * @param[inout] tc Pointer to handle to be initialized.
 * @param[in] target Target architecture. @see rtcu_toolchain_target_t
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_toolchain_init(rtcu_toolchain_t *tc,
                                           rtcu_toolchain_target_t target);

/**
 * @brief Finalize a handle of toolchain object.
 * @details Description
 * @param[in] tc Handle of toolchain object to be finalized.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_toolchain_fini(rtcu_toolchain_t tc);

/**
 * @brief Get log string from toolchain object.
 * @details Description
 * @param[in] tc Handle of toolchain object.
 * @param[out] log C string containing log, must be freed by caller.
 * @param[out] size Size of log in bytes.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_toolchain_log(rtcu_toolchain_t tc, char **log,
                                          size_t *size);

/**
 * @brief Run toolchain object to process input data to output data as specified
 kind.
 * @details Description
 * @param[in] tc Handle of toolchain object.
 * @param[in] data_in Array of input data object handles.
 * @param[in] in_count Count of input data objects.
 * @param[out] data_out Array of Output data object handles.
 If user does not manage the array, this API will allocate memory for the output
 array. User must free the array via free().
 * @param[out] out_count Count of output data objects.
 * @param[in] output_kind The kind of output data object. @see rtcu_data_kind_t
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_toolchain_run(
    rtcu_toolchain_t tc, rtcu_data_t data_in[], size_t in_count,
    rtcu_data_t *data_out[], size_t *out_count, rtcu_data_kind_t output_kind);

/**
 * @brief Bundle input data objects to a fatbin data object.
 * @details Description
 * @param[in] tc Handle of toolchain object.
 * @param[in] data_in Array of input data object handles.
 * @param[in] in_count Count of input data objects.
 * @param[out] data_out Output data object handle.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_toolchain_bundle_fatbin(rtcu_toolchain_t tc,
                                                    rtcu_data_t data_in[],
                                                    size_t in_count,
                                                    rtcu_data_t *data_out);

/**
 * @brief Unbundle input fatbin data object to output data objects.
 * @details Description
 * @param[in] tc Handle of toolchain object.
 * @param[in] data_in Array of input data object handles.
 * @param[out] data_out Array of output data object handles. If user does not
  manage the array, this API will allocate memory for the output array. User
 must free the array via free().
 * @param[out] out_count Count of output data objects.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_toolchain_unbundle_fatbin(rtcu_toolchain_t tc,
                                                      rtcu_data_t data_in,
                                                      rtcu_data_t *data_out[],
                                                      size_t *out_count);

/**
 * @brief Disassemble instruction at address with instruction buffer.
 * @details Description
 * @param[in] tc Handle of toolchain object.
 * @param[in] addr Address of instruction.
 * @param[in] inst_ptr Pointer to instruction buffer.
 * @param[out] size Size of instruction in bytes.
 * @param[out] cstr C string containing disassembled instruction, must be
 managed by caller.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_toolchain_disassemble_instruction(
    rtcu_toolchain_t tc, uint64_t addr, const char *inst_ptr, uint64_t *size,
    char cstr[]);

/**
 * @}
 */

/**
 * @defgroup Executable
 * Executable object related functions.
 * @{
 */

/**
 * @brief Initialize a handle of executable object from data object containing
  executable data.
 * @details Description
 * @param[inout] exe Pointer to handle to be initialized.
 * @param[in] data Handle of data object containing executable data.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_init(rtcu_executable_t *exe,
                                            rtcu_data_t data);

/**
 * @brief Finalize a handle of executable object.
 * @details Description
 * @param[in] exe Handle of executable object to be finalized.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_fini(rtcu_executable_t exe);

/**
 * @brief Get count of segments in executable object.
 * @details Description
 * @param[in] exe Handle of executable object.
 * @param[out] count The number of segments.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_count_segments(rtcu_executable_t exe,
                                                      size_t *count);

/**
 * @brief Get segment information from executable object.
 * @details Description
 * @param[in] exe Handle of executable object.
 * @param[in] index Index of segment.
 * @param[out] info Pointer to segment information. @see rtcu_segment_info_t
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_get_segment_info(
    rtcu_executable_t exe, size_t index, rtcu_segment_info_t *info);

/**
 * @brief Iterate segments in executable object.
 * @details Description
 * @param[in] exe Handle of executable object.
 * @param[in] callback Callback function to be called for each segment.
 * @param[in] user_data User data to be passed to callback function.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_iterate_segments(
    rtcu_executable_t exe,
    rtcu_status_t (*callback)(rtcu_segment_info_t *info, void *user_data),
    void *user_data);

/**
 * @brief Get count of sections in executable object.
 * @details Description
 * @param[in] exe Handle of executable object.
 * @param[out] count The number of sections.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_count_sections(rtcu_executable_t exe,
                                                      size_t *count);

/**
 * @brief Get section information from executable object.
 * @details Description
 * @param[in] exe Handle of executable object.
 * @param[in] index Index of section.
 * @param[out] info Pointer to section information. @see rtcu_section_info_t
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_get_section_info(
    rtcu_executable_t exe, size_t index, rtcu_section_info_t *info);

/**
 * @brief Iterate sections in executable object.
 * @details Description
 * @param[in] exe Handle of executable object.
 * @param[in] callback Callback function to be called for each section.
 * @param[in] user_data User data to be passed to callback function.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_iterate_sections(
    rtcu_executable_t exe,
    rtcu_status_t (*callback)(rtcu_section_info_t *info, void *user_data),
    void *user_data);

/**
 * @brief Get count of symbols in executable object.
 * @details Description
 * @param[in] exe Handle of executable object.
 * @param[out] count The number of symbols.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_count_symbols(rtcu_executable_t exe,
                                                     size_t *count);

/**
 * @brief Get symbol information from executable object.
 * @details Description
 * @param[in] exe Handle of executable object.
 * @param[in] index Index of symbol.
 * @param[out] info Pointer to symbol information. @see rtcu_symbol_info_t
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_get_symbol_info(
    rtcu_executable_t exe, size_t index, rtcu_symbol_info_t *info);

/**
 * @brief Iterate symbols in executable object.
 * @details Description
 * @param[in] exe Handle of executable object.
 * @param[in] callback Callback function to be called for each symbol.
 * @param[in] user_data User data to be passed to callback function.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_iterate_symbols(
    rtcu_executable_t exe,
    rtcu_status_t (*callback)(rtcu_symbol_info_t *info, void *user_data),
    void *user_data);

/**
 * @brief Get count of relocations in executable object.
 * @details Description
 * @param[in] exe Handle of executable object.
 * @param[out] count The number of relocations.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_count_relocations(rtcu_executable_t exe,
                                                         size_t *count);

/**
 * @brief Get relocation information from executable object.
 * @details Description
 * @param[in] exe Handle of executable object.
 * @param[in] index Index of relocation.
 * @param[out] info Pointer to relocation information. @see
 * rtcu_relocation_info_t
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_get_relocation_info(
    rtcu_executable_t exe, size_t index, rtcu_relocation_info_t *info);

/**
 * @brief Iterate relocations in executable object.
 * @details Description
 * @param[in] exe Handle of executable object.
 * @param[in] callback Callback function to be called for each relocation.
 * @param[out] user_data User data to be passed to callback function.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_executable_iterate_relocations(
    rtcu_executable_t exe,
    rtcu_status_t (*callback)(rtcu_relocation_info_t *info, void *user_data),
    void *user_data);

/**
 * @}
 */

/**
 * @defgroup Kernel
 * Kernel object related functions.
 * @{
 */

/**
 * @brief Initialize kernel object by kernel function name from executable
 * object.
 * @details Description
 * @param[inout] kernel Pointer to kernel object to be initialized.
 * @param[in] sym_name The name of kernel function symbol.
 * @param[in] exe Handle of executable object.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_kernel_init(rtcu_kernel_t *kernel,
                                        const char *sym_name,
                                        rtcu_executable_t exe);

/**
 * @brief Get the count of arguments of kernel function signature.
 * @details Description
 * @param[in] kernel Handle of kernel object.
 * @param[out] count The number of arguments.
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_kernel_count_arguments(rtcu_kernel_t kernel,
                                                   size_t *count);

/**
 * @brief Get the argument information of kernel function.
 * @details Description
 * @param[in] kernel Handle of kernel object.
 * @param[in] index Index of argument.
 * @param[out] info Pointer to argument information. @see rtcu_argument_info_t
 * @return Status code. @see rtcu_status_t
 */
rtcu_status_t RTCU_API rtcu_kernel_get_argument_info(
    rtcu_kernel_t kernel, uint32_t index, rtcu_argument_info_t *info);

/**
 * @}
 */

#ifdef __cplusplus
} /* end extern "C" block */

#endif

#endif
