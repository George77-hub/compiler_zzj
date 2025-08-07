#pragma once

#include <memory>
#include <string>
#include <vector>

#include "llvm/Support/raw_ostream.h"

namespace llvm {
class MCRegisterInfo;
class MCAsmInfo;
class MCInstrInfo;
class MCSubtargetInfo;
class MCContext;
class MCDisassembler;
class MCInstPrinter;
namespace object {
class ObjectFile;
}  // namespace object
}  // namespace llvm

namespace rtcu {

class Executable;

class Disassembler final {
 public:
  explicit Disassembler(const std::string &isa_name,
                        llvm::raw_ostream &log = llvm::outs());
  Disassembler(const Disassembler &other) = delete;
  Disassembler(Disassembler *other) = delete;
  ~Disassembler();
  int DisasmInstruction(const uint8_t *data, uint64_t address,
                        std::string &inst_str, uint64_t &actual_size);
  int DisasmExecutable(Executable *exe, std::string &out);
  int DisasmFile(const std::string &path, std::string &out);
  int DisasmBinary(const uint8_t *data, uint64_t size, std::string &out);

 private:
  int Init();
  bool HasInit() { return inst_printer_ != nullptr; }
  int DisasmObjectFile(llvm::object::ObjectFile *obj, llvm::raw_ostream &os);

  std::string isa_name_;
  llvm::raw_ostream &log_;

  std::unique_ptr<llvm::MCRegisterInfo> mri_;
  std::unique_ptr<llvm::MCAsmInfo> mai_;
  std::unique_ptr<llvm::MCInstrInfo> mii_;
  std::unique_ptr<llvm::MCSubtargetInfo> sti_;
  std::unique_ptr<llvm::MCContext> ctx_;
  std::unique_ptr<llvm::MCDisassembler> dis_asm_;
  std::unique_ptr<llvm::MCInstPrinter> inst_printer_;
};

}  // namespace rtcu
