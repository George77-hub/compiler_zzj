#pragma once

#include <string>

#include "llvm/Support/raw_ostream.h"
#include "rtcu.h"
#include "rtcu_object.hpp"

namespace rtcu {

class Disassembler;
class Compiler;

class ToolChain : public rtcu_toolchain {
 public:
  ToolChain(const std::string &isa_name);
  ToolChain(const ToolChain &other) = delete;
  ToolChain(ToolChain *other) = delete;
  ~ToolChain();

  int Init();
  int DisassembleInstruction(uint64_t address, const uint8_t *data,
                             std::string &InstStr, uint64_t &actual_size);
  int DefaultRun(std::vector<Data *> &inputs, std::vector<Data *> &outputs,
                 rtcu_data_kind_t kind);
  int Preprocess(std::vector<Data *> &inputs, std::vector<Data *> &outputs);
  int SourceToByteCode(std::vector<Data *> &inputs,
                       std::vector<Data *> &outputs);
  int ByteCodeToRelocatable(std::vector<Data *> &inputs,
                            std::vector<Data *> &outputs);
  int RelocatableToExecutable(std::vector<Data *> &inputs,
                              std::vector<Data *> &outputs);
  int Bundle(std::vector<Data *> &inputs, std::vector<Data *> &outputs);
  int Unbundle(std::vector<Data *> &inputs, std::vector<Data *> &outputs);
  const std::string &GetLog() {
    log_.flush();
    return log_str_;
  }

 private:
  int MakeDirectories();
  void RemoveDirectories();
  int ArgsAppendTarget(std::vector<const char *> &argv);
  int ArgsAppendInclude(std::vector<const char *> &argv);
  int ArgsAppendTopsLang(std::vector<const char *> &argv);
  int ArgsAppendLinking(std::vector<const char *> &argv);
  int GenerateIncludeInputs(std::vector<Data *> &inputs);
  int CompileMultiOutputs(std::vector<const char *> &argv,
                          std::vector<Data *> &inputs,
                          std::vector<Data *> &outputs,
                          const std::string &output_suffix,
                          rtcu_data_kind_t output_type);
  int CompileSingleOutput(std::vector<const char *> &argv,
                          std::vector<Data *> &inputs,
                          std::vector<Data *> &outputs,
                          const std::string &output_suffix,
                          rtcu_data_kind_t output_type);

  std::string isa_name_;

  std::string log_str_;
  llvm::raw_string_ostream log_;

  std::string tmp_dir_;
  std::string input_dir_;
  std::string output_dir_;
  std::string include_dir_;

  std::unique_ptr<Disassembler> disassembler_;
  std::unique_ptr<Compiler> compiler_;
};

}  // namespace rtcu
