#include "rtcu_tool_chain.hpp"

#include <memory>
#include <string>

#include "clang/Basic/Stack.h"
#include "clang/Basic/TargetOptions.h"
#include "clang/CodeGen/ObjectFilePCHContainerOperations.h"
#include "clang/Config/config.h"
#include "clang/Driver/Compilation.h"
#include "clang/Driver/DriverDiagnostic.h"
#include "clang/Driver/Options.h"
#include "clang/Driver/ToolChain.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/CompilerInvocation.h"
#include "clang/Frontend/FrontendDiagnostic.h"
#include "clang/Frontend/TextDiagnosticBuffer.h"
#include "clang/Frontend/TextDiagnosticPrinter.h"
#include "clang/Frontend/Utils.h"
#include "clang/FrontendTool/Utils.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Config/llvm-config.h"
#include "llvm/LinkAllPasses.h"
#include "llvm/Option/Arg.h"
#include "llvm/Option/ArgList.h"
#include "llvm/Option/OptTable.h"
#include "llvm/Support/BuryPointer.h"
#include "llvm/Support/Compiler.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/ManagedStatic.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Process.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/Signals.h"
#include "llvm/Support/TargetRegistry.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/TimeProfiler.h"
#include "llvm/Support/Timer.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"
#include "rtcu.h"
#include "rtcu_bundler.hpp"
#include "rtcu_compiler.hpp"
#include "rtcu_data.hpp"
#include "rtcu_disassembler.hpp"
#include "rtcu_environment.hpp"
#include "rtcu_isa.hpp"

using namespace llvm;
using namespace llvm::opt;
using namespace llvm::sys;
using namespace clang;
using namespace clang::driver;
using namespace clang::driver::options;

namespace rtcu {

ToolChain::ToolChain(const std::string &isa_name)
    : isa_name_(isa_name),
      log_str_(""),
      log_(log_str_),
      disassembler_(nullptr),
      compiler_(nullptr) {}

ToolChain::~ToolChain() { RemoveDirectories(); }

int ToolChain::DisassembleInstruction(uint64_t address, const uint8_t *data,
                                      std::string &InstStr,
                                      uint64_t &actual_size) {
  return disassembler_->DisasmInstruction(data, address, InstStr, actual_size);
}

int ToolChain::DefaultRun(std::vector<Data *> &inputs,
                          std::vector<Data *> &outputs, rtcu_data_kind_t kind) {
  int ret = -1;

  // DataSet src, src_out, header;
  auto src = GetDataListByKind(inputs, RTCU_DATA_KIND_SOURCE);
  if (src.empty()) return -1;

  auto header = GetDataListByKind(inputs, RTCU_DATA_KIND_HEADER);
  src.insert(src.end(), header.begin(), header.end());

  std::vector<Data *> src_out;
  ret = Preprocess(src, src_out);
  if (ret) return ret;

  if (kind == RTCU_DATA_KIND_SOURCE) {
    outputs.insert(outputs.end(), src_out.begin(), src_out.end());
    return ret;
  }

  auto bc = GetDataListByKind(inputs, RTCU_DATA_KIND_BC);
  ret = SourceToByteCode(src, bc);
  if (ret) return ret;

  if (kind == RTCU_DATA_KIND_BC) {
    outputs.insert(outputs.end(), bc.begin(), bc.end());
    return ret;
  }

  auto reloc = GetDataListByKind(inputs, RTCU_DATA_KIND_RELOCATABLE);
  ret = ByteCodeToRelocatable(bc, reloc);
  if (ret) return ret;

  if (kind == RTCU_DATA_KIND_RELOCATABLE) {
    outputs.insert(outputs.end(), reloc.begin(), reloc.end());
    return ret;
  }

  auto exe = GetDataListByKind(inputs, RTCU_DATA_KIND_EXECUTABLE);
  ret = RelocatableToExecutable(reloc, exe);
  if (ret) return ret;

  if (kind == RTCU_DATA_KIND_EXECUTABLE) {
    outputs.insert(outputs.end(), exe.begin(), exe.end());
    return ret;
  }

  auto fatbin = GetDataListByKind(inputs, RTCU_DATA_KIND_FATBIN);
  ret = RelocatableToExecutable(exe, fatbin);
  if (kind == RTCU_DATA_KIND_FATBIN) {
    outputs.insert(outputs.end(), fatbin.begin(), fatbin.end());
    return ret;
  }

  return ret;
}

int ToolChain::Preprocess(std::vector<Data *> &inputs,
                          std::vector<Data *> &outputs) {
  int ret = -1;

  std::vector<const char *> argv;

  ArgsAppendTarget(argv);
  ArgsAppendInclude(argv);
  ArgsAppendTopsLang(argv);

  argv.push_back("-E");

  GenerateIncludeInputs(inputs);

  ret = CompileMultiOutputs(argv, inputs, outputs, ".i", RTCU_DATA_KIND_SOURCE);

  return ret;
}

int ToolChain::SourceToByteCode(std::vector<Data *> &inputs,
                                std::vector<Data *> &outputs) {
  int ret = -1;

  std::vector<const char *> argv;

  ArgsAppendTarget(argv);
  ArgsAppendInclude(argv);
  ArgsAppendTopsLang(argv);

  argv.push_back("-c");
  argv.push_back("-emit-llvm");

  GenerateIncludeInputs(inputs);

  ret = CompileMultiOutputs(argv, inputs, outputs, ".bc", RTCU_DATA_KIND_BC);

  return ret;
}

int ToolChain::ByteCodeToRelocatable(std::vector<Data *> &inputs,
                                     std::vector<Data *> &outputs) {
  int ret = -1;

  std::vector<const char *> argv;

  ArgsAppendTarget(argv);

  argv.push_back("-ffunction-sections");
  argv.push_back("-c");

  ret = CompileMultiOutputs(argv, inputs, outputs, ".o",
                            RTCU_DATA_KIND_RELOCATABLE);

  return ret;
}

int ToolChain::RelocatableToExecutable(std::vector<Data *> &inputs,
                                       std::vector<Data *> &outputs) {
  int ret = -1;

  std::vector<const char *> argv;

  ArgsAppendTarget(argv);
  ArgsAppendLinking(argv);

  ret = CompileSingleOutput(argv, inputs, outputs, ".so",
                            RTCU_DATA_KIND_EXECUTABLE);

  return ret;
}

int ToolChain::Bundle(std::vector<Data *> &inputs,
                      std::vector<Data *> &outputs) {
  int ret = -1;
  auto *output = new Data("bundle.topsfb", RTCU_DATA_KIND_FATBIN);

  ret = BundleFatbin(inputs, output, isa_name_);
  if (ret) return ret;

  outputs.push_back(output);
  return ret;
}

int ToolChain::Unbundle(std::vector<Data *> &inputs,
                        std::vector<Data *> &outputs) {
  int ret = -1;

  if (inputs.empty()) return ret;

  auto *input = inputs.at(0);

  ret = UnBundleFatbin(input, outputs, isa_name_);
  if (ret) return ret;

  return ret;
}

int ToolChain::Init() {
  int ret;

  if (!IsValidISAName(isa_name_)) return -1;

  ret = MakeDirectories();
  if (ret) return ret;

  compiler_.reset(new Compiler(log_));
  disassembler_.reset(new Disassembler(std::string(isa_name_), log_));

  return ret;
}

int ToolChain::MakeDirectories() {
  llvm::SmallString<128> tmp_dir;
  llvm::SmallString<128> input_dir;
  llvm::SmallString<128> output_dir;
  llvm::SmallString<128> include_dir;

  if (fs::createUniqueDirectory("rtcu", tmp_dir)) {
    return -1;
  }

  input_dir = tmp_dir;
  path::append(input_dir, "input");
  if (fs::create_directory(input_dir)) return -1;

  output_dir = tmp_dir;
  path::append(output_dir, "output");
  if (fs::create_directory(output_dir)) return -1;

  include_dir = tmp_dir;
  path::append(include_dir, "include");
  if (fs::create_directory(include_dir)) return -1;

  tmp_dir_ = std::string(tmp_dir.data(), tmp_dir.size());
  input_dir_ = std::string(input_dir.data(), input_dir.size());
  output_dir_ = std::string(output_dir.data(), output_dir.size());
  include_dir_ = std::string(include_dir.data(), include_dir.size());

  return 0;
}

void ToolChain::RemoveDirectories() {
  if (tmp_dir_.empty()) return;

  fs::remove_directories(tmp_dir_);
}

int ToolChain::ArgsAppendTarget(std::vector<const char *> &argv) {
  argv.push_back("-target");
  argv.push_back(GetTriple(isa_name_).data());
  argv.push_back(GetMCPU(isa_name_).data());

  return 0;
}

int ToolChain::ArgsAppendInclude(std::vector<const char *> &argv) {
  argv.push_back("-I");
  argv.push_back(include_dir_.c_str());

  argv.push_back("-I");
  argv.push_back(input_dir_.c_str());

  return 0;
}

int ToolChain::ArgsAppendTopsLang(std::vector<const char *> &argv) {
  argv.push_back("-x");
  argv.push_back("tops");
  argv.push_back("-std=c++11");
  argv.push_back("-target");
  argv.push_back("x86_64-unknown-linux-gnu");
  argv.push_back("--cuda-device-only");
  argv.push_back("-isystem");
  argv.push_back(Environment::Get().TopsIncludePath().data());
  argv.push_back("-isystem");
  argv.push_back(Environment::Get().ClangPath().data());
  argv.push_back("-isystem");
  argv.push_back(Environment::Get().ClangIncludePath().data());
  argv.push_back("-isystem");
  argv.push_back(Environment::Get().TopsBuiltinFuncIncludePath().data());

  return 0;
}

int ToolChain::ArgsAppendLinking(std::vector<const char *> &argv) {
  argv.push_back(GetMArch(isa_name_).data());

  return 0;
}

int ToolChain::GenerateIncludeInputs(std::vector<Data *> &inputs) {
  for (auto *input : inputs) {
    if (input->GetKind() != RTCU_DATA_KIND_HEADER) continue;
    if (input->WriteFile(input->GetFilePath(include_dir_))) return -1;
  }

  return 0;
}

int ToolChain::CompileMultiOutputs(std::vector<const char *> &argv,
                                   std::vector<Data *> &inputs,
                                   std::vector<Data *> &outputs,
                                   const std::string &output_suffix,
                                   rtcu_data_kind_t output_type) {
  for (auto *input : inputs) {
    if (input->GetKind() != RTCU_DATA_KIND_SOURCE &&
        input->GetKind() != RTCU_DATA_KIND_BC &&
        input->GetKind() != RTCU_DATA_KIND_RELOCATABLE &&
        input->GetKind() != RTCU_DATA_KIND_EXECUTABLE)
      continue;

    auto input_path = input->GetFilePath(input_dir_);
    if (input->WriteFile(input_path)) return -1;

    std::string output_filename = input->GetName() + output_suffix;
    auto *output = new Data(output_filename, output_type);
    auto output_path = output->GetFilePath(output_dir_);

    argv.push_back(input_path.data());
    argv.push_back("-o");
    argv.push_back(output_path.data());

    if (compiler_->Invoke(argv)) {
      return -1;
      // execOutOfProcessCompilation(tmp, log_);
    }

    output->ReadFile(output_path);
    outputs.push_back(output);
  }

  return 0;
}

int ToolChain::CompileSingleOutput(std::vector<const char *> &argv,
                                   std::vector<Data *> &inputs,
                                   std::vector<Data *> &outputs,
                                   const std::string &output_suffix,
                                   rtcu_data_kind_t output_type) {
  SmallVector<std::string, 128> inputs_tmp;
  for (auto *input : inputs) {
    if (input->GetKind() != RTCU_DATA_KIND_SOURCE &&
        input->GetKind() != RTCU_DATA_KIND_BC &&
        input->GetKind() != RTCU_DATA_KIND_RELOCATABLE &&
        input->GetKind() != RTCU_DATA_KIND_EXECUTABLE)
      continue;

    inputs_tmp.push_back(input->GetFilePath(input_dir_));
    if (input->WriteFile(inputs_tmp.back())) return -1;

    argv.push_back(inputs_tmp.back().c_str());
  }

  std::string output_filename = (Twine("a.out") + output_suffix).str();

  auto *output = new Data(output_filename, output_type);
  auto output_path = output->GetFilePath(output_dir_);

  argv.push_back("-o");
  argv.push_back(output_path.data());

  if (compiler_->Invoke(argv)) {
    // execOutOfProcessCompilation(argv, log_);
  }

  output->ReadFile(output_path);
  outputs.push_back(output);

  return 0;
}

}  // namespace rtcu
