#include "rtcu_disassembler.hpp"

#include "clang/Frontend/FrontendDiagnostic.h"
#include "llvm/ADT/Triple.h"
#include "llvm/MC/MCAsmBackend.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCCodeEmitter.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCDisassembler/MCDisassembler.h"
#include "llvm/MC/MCInstPrinter.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCObjectFileInfo.h"
#include "llvm/MC/MCObjectWriter.h"
#include "llvm/MC/MCParser/MCAsmParser.h"
#include "llvm/MC/MCParser/MCTargetAsmParser.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/MCTargetOptions.h"
#include "llvm/Object/Archive.h"
#include "llvm/Object/COFF.h"
#include "llvm/Object/COFFImportFile.h"
#include "llvm/Object/ELFObjectFile.h"
#include "llvm/Object/MachO.h"
#include "llvm/Object/MachOUniversal.h"
#include "llvm/Object/ObjectFile.h"
#include "llvm/Object/Wasm.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Host.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Signals.h"
#include "llvm/Support/StringSaver.h"
#include "llvm/Support/TargetRegistry.h"
#include "llvm/Support/TargetSelect.h"
#include "rtcu_isa.hpp"

using namespace llvm;
using namespace llvm::sys;
using namespace llvm::object;

namespace rtcu {

Disassembler::Disassembler(const std::string &isa_name, llvm::raw_ostream &log)
    : isa_name_(isa_name), log_(log) {}

Disassembler::~Disassembler() {}

int Disassembler::Init() {
  if (HasInit()) return 0;

  LLVMInitializeDTUTarget();
  LLVMInitializeDTUTargetInfo();
  LLVMInitializeDTUTargetMC();
  LLVMInitializeDTUDisassembler();
  LLVMInitializeDTUAsmParser();
  LLVMInitializeDTUAsmPrinter();

  auto tt = GetTriple(isa_name_);

  std::string error;
  const Target *target = TargetRegistry::lookupTarget(tt, error);
  if (!target) {
    log_ << error << ": " << tt << "\n";
    return -1;
  }
  mri_.reset(target->createMCRegInfo(tt));
  if (!mri_) return -1;

  llvm::MCTargetOptions MCOptions;
  mai_.reset(target->createMCAsmInfo(*mri_, tt, MCOptions));
  if (!mai_) return -1;

  mii_.reset(target->createMCInstrInfo());
  if (!mii_) return 0;

  sti_.reset(target->createMCSubtargetInfo(tt, GetProcessor(isa_name_), ""));
  if (!sti_) return -1;

  ctx_.reset(new (std::nothrow) MCContext(mai_.get(), mri_.get(), nullptr));
  if (!ctx_) return -1;

  dis_asm_.reset(target->createMCDisassembler(*sti_, *ctx_));
  if (!dis_asm_) return -1;

  inst_printer_.reset(target->createMCInstPrinter(
      Triple(tt), mai_->getAssemblerDialect(), *mai_, *mii_, *mri_));
  if (!inst_printer_) return -1;

  return 0;
}

int Disassembler::DisasmInstruction(const uint8_t *data, uint64_t address,
                                    std::string &inst_str,
                                    uint64_t &actual_size) {
  if (Init()) return -1;

  uint64_t read_size = mai_->getMaxInstLength();

  MCInst inst;
  std::string annotations;
  raw_string_ostream annotations_stream(annotations);
  if (dis_asm_->getInstruction(
          inst, actual_size, llvm::makeArrayRef<uint8_t>(data, read_size),
          address, annotations_stream) != MCDisassembler::Success)
    return -1;

  raw_string_ostream inst_stream(inst_str);
  inst_printer_->printInst(&inst, address, annotations_stream.str(), *sti_,
                           inst_stream);

  return 0;
}

int Disassembler::DisasmExecutable(Executable *exe, std::string &out) {
  if (Init()) return -1;

  return 0;
}

int Disassembler::DisasmFile(const std::string &path, std::string &out) {
  if (Init()) return -1;

  auto ret = createBinary(path);
  if (!ret) return -1;

  OwningBinary<Binary> ob = std::move(ret.get());
  Binary &bin = *ob.getBinary();

  ObjectFile *obj = dyn_cast<ObjectFile>(&bin);
  if (!obj) return -1;

  llvm::raw_string_ostream out_stream(out);

  return DisasmObjectFile(obj, out_stream);
}

int Disassembler::DisasmBinary(const uint8_t *data, uint64_t size,
                               std::string &out) {
  if (Init()) return -1;

  MemoryBufferRef buffer(StringRef((const char *)data, (size_t)size),
                         "object file");

  // Create an ObjectFile from the buffer
  Expected<std::unique_ptr<ObjectFile>> ret =
      ObjectFile::createObjectFile(buffer);
  if (!ret) {
    return -1;
  }

  llvm::raw_string_ostream out_stream(out);

  return DisasmObjectFile(ret->release(), out_stream);
}

int Disassembler::DisasmObjectFile(llvm::object::ObjectFile *obj,
                                   llvm::raw_ostream &os) {
  Triple triple(obj->makeTriple());
  auto s = triple.getArchName();
  if (s != GetArch(isa_name_)) {
    log_ << "Invalid Arch:" << s << "\n";
    return -1;
  }

  for (const SectionRef &section : obj->sections()) {
    StringRef name;
    if (Expected<StringRef> name_or_err = section.getName())
      name = *name_or_err;
    else
      continue;

    if (name.startswith(".text")) {
      StringRef bytes;

      Expected<StringRef> content_or_err = section.getContents();
      if (!content_or_err) continue;

      bytes = content_or_err.get();
      ArrayRef<uint8_t> arr(reinterpret_cast<const uint8_t *>(bytes.data()),
                            bytes.size());
      uint64_t addr = section.getAddress();
      uint64_t size = section.getSize();
      uint64_t index = 0;
      while (index < size) {
        MCInst inst;
        uint64_t bytesconsumed;

        if (dis_asm_->getInstruction(inst, bytesconsumed, arr.slice(index),
                                     addr + index, nulls())) {
          os << format("%08" PRIx64 ":", addr + index);
          inst_printer_->printInst(&inst, addr + index, "", *sti_, os);
          os << "\n";
          index += bytesconsumed;
        } else {
          os << format("%08" PRIx64 ":", addr + index);
          os << " ???\n";
          index += bytesconsumed;
        }
      }
    }
  }

  return 0;
}
}  // namespace rtcu
