#include "rtcu.h"

#include "rtcu_bundler.hpp"
#include "rtcu_data.hpp"
#include "rtcu_executable.hpp"
#include "rtcu_kernel.hpp"
#include "rtcu_tool_chain.hpp"

using namespace rtcu;

rtcu_status_t RTCU_API rtcu_data_init(rtcu_data_t *data, const char *name,
                                      const char *bytes, size_t size,
                                      rtcu_data_kind_t kind) {
  if (!data || !name || !bytes) return RTCU_STATUS_INVALID_ARGUMENT;

  *data = nullptr;

  Data *dobj = new Data(name, kind);

  if (size == 0) {
    if (kind == RTCU_DATA_KIND_FATBIN)
      size = QueryBundleBufferSize(bytes);
    else if (kind == RTCU_DATA_KIND_EXECUTABLE)
      size = QueryExecutableBufferSize(bytes);
    else
      size = strlen(bytes);
  }

  if (size == 0) {
    delete dobj;
    return RTCU_STATUS_INVALID_ARGUMENT;
  }

  dobj->SetContent(bytes, size);

  *data = to_handle(dobj);

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_data_init_from_file(rtcu_data_t *data,
                                                const char *name,
                                                const char *path,
                                                rtcu_data_kind_t kind) {
  if (!data || !name) return RTCU_STATUS_INVALID_ARGUMENT;

  *data = nullptr;

  Data *dobj = new Data(name, kind);

  if (dobj->ReadFile(std::string(path))) {
    delete dobj;
    return RTCU_STATUS_ERROR;
  }

  *data = to_handle(dobj);

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_data_fini(rtcu_data_t data) {
  auto *dobj = to_obj(data);

  if (dobj)
    dobj->Release();

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_data_dump(rtcu_data_t data, const char *path) {
  auto *dobj = to_obj(data);

  if (dobj->WriteFile(std::string(path))) return RTCU_STATUS_ERROR;

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_data_get_buffer(rtcu_data_t data,
                                            const char **bytes, size_t *size) {
  auto *dobj = to_obj(data);

  *bytes = dobj->GetContent();
  *size = dobj->GetSize();

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_toolchain_init(rtcu_toolchain_t *tc,
                                           rtcu_toolchain_target_t target) {
  if (!tc) return RTCU_STATUS_ERROR;

  *tc = nullptr;

  std::string isa_name;
  if (target == RTCU_TOOLCHAIN_TARGET_PAVO) {
    isa_name = "dtu-enflame-tops-gcu200";
  } else if (target == RTCU_TOOLCHAIN_TARGET_DORADO) {
    isa_name = "dtu-enflame-tops-gcu210";
  } else if (target == RTCU_TOOLCHAIN_TARGET_SCORPIO) {
    isa_name = "dtu-enflame-tops-gcu300";
  } else if (target == RTCU_TOOLCHAIN_TARGET_LIBRA) {
    isa_name = "gcu-enflame-tops-gcu400";
  } else if (target == RTCU_TOOLCHAIN_TARGET_DRACO) {
    isa_name = "gcu-enflame-tops-gcu500";
  } else {
    return RTCU_STATUS_INVALID_ARGUMENT;
  }

  auto tobj = new ToolChain(std::string(isa_name));

  tobj->Init();

  *tc = to_handle(tobj);

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_toolchain_fini(rtcu_toolchain_t tc) {
  auto *tobj = to_obj(tc);

  if (tobj)
    delete tobj;

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_toolchain_log(rtcu_toolchain_t tc, char **log,
                                          size_t *size) {
  auto *tobj = to_obj(tc);
  std::string log_str = tobj->GetLog();

  char *c = (char*)malloc(log_str.size());
  size_t s = log_str.size();
  memcpy(c, log_str.c_str(), s);

  *log = c;
  *size = s;

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_toolchain_run(
    rtcu_toolchain_t tc, rtcu_data_t data_in[], size_t in_count,
    rtcu_data_t *data_out[], size_t *out_count, rtcu_data_kind_t output_kind) {
  auto *tobj = to_obj(tc);
  auto inputs = to_objs(data_in, in_count);
  std::vector<Data *> outputs;

  if (tobj->DefaultRun(inputs, outputs, output_kind)) return RTCU_STATUS_ERROR;

  if (!data_out) return RTCU_STATUS_ERROR;

  auto *output_ptr = to_handles(outputs);

  if (!(*data_out)) {
    *data_out = output_ptr;
  } else {
    memcpy(*data_out, output_ptr, sizeof(rtcu_data_t) * outputs.size());
  }

  *out_count = outputs.size();

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_toolchain_bundle_fatbin(rtcu_toolchain_t tc,
                                                    rtcu_data_t data_in[],
                                                    size_t in_count,
                                                    rtcu_data_t *data_out) {
  auto *tobj = to_obj(tc);
  auto inputs = to_objs(data_in, in_count);

  std::vector<Data *> outputs;
  if (tobj->Bundle(inputs, outputs)) return RTCU_STATUS_ERROR;

  if (outputs.size() != 1) return RTCU_STATUS_ERROR;

  *data_out = to_handle(outputs[0]);

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_toolchain_unbundle_fatbin(rtcu_toolchain_t tc,
                                                      rtcu_data_t data_in,
                                                      rtcu_data_t *data_out[],
                                                      size_t *out_count) {
  auto *tobj = to_obj(tc);
  auto *input = to_obj(data_in);

  if (input->GetKind() != RTCU_DATA_KIND_FATBIN) return RTCU_STATUS_ERROR;

  std::vector<Data *> inputs;
  std::vector<Data *> outputs;
  inputs.push_back(input);
  if (tobj->Unbundle(inputs, outputs)) return RTCU_STATUS_ERROR;

  if (!(*data_out)) {
    *data_out = to_handles(outputs);
  } else {
    memcpy(*data_out, to_handles(outputs),
           sizeof(rtcu_data_t) * outputs.size());
  }

  *out_count = outputs.size();

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_toolchain_disassemble_instruction(
    rtcu_toolchain_t tc, uint64_t addr, const char *inst_ptr, uint64_t *size,
    char cstr[]) {
  auto *tobj = to_obj(tc);

  std::string inst;
  uint64_t inst_size;
  tobj->DisassembleInstruction(addr, (const uint8_t *)inst_ptr, inst,
                               inst_size);

  memcpy(cstr, inst.data(), inst.size());
  cstr[inst.size()] = '\0';
  *size = inst_size;

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_init(rtcu_executable_t *exe,
                                            rtcu_data_t data) {
  Data *dobj = to_obj(data);

  *exe = nullptr;

  Executable *eobj = new Executable(dobj);

  eobj->Init();

  *exe = to_handle(eobj);

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_fini(rtcu_executable_t exe) {
  auto *eobj = to_obj(exe);
  if (eobj)
    eobj->Release();
  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_count_segments(rtcu_executable_t exe,
                                                      size_t *count) {
  auto *eobj = to_obj(exe);

  *count = eobj->GetSegmentCount();

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_get_segment_info(
    rtcu_executable_t exe, size_t index, rtcu_segment_info_t *info) {
  auto *eobj = to_obj(exe);

  auto seg = eobj->GetSegment(index);
  memcpy(info, &seg, sizeof(rtcu_segment_info_t));

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_iterate_segments(
    rtcu_executable_t exe,
    rtcu_status_t (*callback)(rtcu_segment_info_t *info, void *user_data),
    void *user_data) {
  auto *eobj = to_obj(exe);
  rtcu_status_t ret;

  for (size_t i = 0; i < eobj->GetSegmentCount(); i++) {
    auto seg = eobj->GetSegment(i);

    ret = callback(&seg, user_data);
    if (ret) return ret;
  }

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_count_sections(rtcu_executable_t exe,
                                                      size_t *count) {
  auto *eobj = to_obj(exe);

  *count = eobj->GetSectionCount();

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_get_section_info(
    rtcu_executable_t exe, size_t index, rtcu_section_info_t *info) {
  auto *eobj = to_obj(exe);
  auto sec = eobj->GetSection(index);
  memcpy(info, &sec, sizeof(rtcu_section_info_t));
  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_iterate_sections(
    rtcu_executable_t exe,
    rtcu_status_t (*callback)(rtcu_section_info_t *info, void *user_data),
    void *user_data) {
  auto *eobj = to_obj(exe);
  rtcu_status_t ret;

  for (size_t i = 0; i < eobj->GetSectionCount(); i++) {
    auto sec = eobj->GetSection(i);

    ret = callback(&sec, user_data);
    if (ret) return ret;
  }
  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_count_symbols(rtcu_executable_t exe,
                                                     size_t *count) {
  auto *eobj = to_obj(exe);

  *count = eobj->GetSymbolCount();

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_get_symbol_info(
    rtcu_executable_t exe, size_t index, rtcu_symbol_info_t *info) {
  auto *eobj = to_obj(exe);

  auto seg = eobj->GetSymbol(index);
  memcpy(info, &seg, sizeof(rtcu_symbol_info_t));

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_iterate_symbols(
    rtcu_executable_t exe,
    rtcu_status_t (*callback)(rtcu_symbol_info_t *info, void *user_data),
    void *user_data) {
  auto *eobj = to_obj(exe);
  rtcu_status_t ret;

  for (size_t i = 0; i < eobj->GetSymbolCount(); i++) {
    auto seg = eobj->GetSymbol(i);

    ret = callback(&seg, user_data);
    if (ret) return ret;
  }

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_count_relocations(rtcu_executable_t exe,
                                                         size_t *count) {
  auto *eobj = to_obj(exe);

  *count = eobj->GetRelocationCount();

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_get_relocation_info(
    rtcu_executable_t exe, size_t index, rtcu_relocation_info_t *info) {
  auto *eobj = to_obj(exe);

  auto seg = eobj->GetRelocation(index);
  memcpy(info, &seg, sizeof(rtcu_relocation_info_t));

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_executable_iterate_relocations(
    rtcu_executable_t exe,
    rtcu_status_t (*callback)(rtcu_relocation_info_t *info, void *user_data),
    void *user_data) {
  auto *eobj = to_obj(exe);
  rtcu_status_t ret;

  for (size_t i = 0; i < eobj->GetRelocationCount(); i++) {
    auto seg = eobj->GetRelocation(i);

    ret = callback(&seg, user_data);
    if (ret) return ret;
  }

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_kernel_init(rtcu_kernel_t *kernel, const char *name,
                                        rtcu_executable_t exe) {
  auto *eobj = to_obj(exe);

  *kernel = nullptr;

  auto *kobj = eobj->GetKernel(name);
  if (!kobj) return RTCU_STATUS_ERROR;

  *kernel = to_handle(kobj);

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_kernel_count_arguments(rtcu_kernel_t kernel,
                                                   size_t *count) {
  auto *kobj = to_obj(kernel);

  *count = kobj->GetNumArgs();

  return RTCU_STATUS_SUCCESS;
}

rtcu_status_t RTCU_API rtcu_kernel_get_argument_info(
    rtcu_kernel_t kernel, uint32_t index, rtcu_argument_info_t *info) {
  auto *kobj = to_obj(kernel);
  auto arg = kobj->GetArgInfo(index);

  info->name = arg.GetName().c_str();
  info->size = arg.GetSize();
  info->offset = arg.GetOffset();
  info->is_buffer = arg.IsBuffer();

  return RTCU_STATUS_SUCCESS;
}
