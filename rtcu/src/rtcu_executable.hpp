#pragma once

#include "llvm/Object/ELFObjectFile.h"
#include "llvm/Support/DTUMetadata.h"
#include "rtcu.h"
#include "rtcu_object.hpp"

namespace rtcu {
class Data;

class Executable : public RefCountedObj<Executable>, public rtcu_executable {
 public:
  Executable(Data *raw_data);
  Executable(const Executable &other) = delete;
  Executable(Executable *other) = delete;
  ~Executable();

  int Init();
  size_t GetSegmentCount() { return segments_.size(); }
  rtcu_segment_info_t GetSegment(uint32_t index) { return segments_[index]; }
  size_t GetSectionCount() { return sections_.size(); }
  rtcu_section_info_t GetSection(uint32_t index) { return sections_[index]; }
  size_t GetSymbolCount() { return symbols_.size(); }
  rtcu_symbol_info_t GetSymbol(uint32_t index) { return symbols_[index]; }
  size_t GetRelocationCount() { return relocations_.size(); }
  rtcu_relocation_info_t GetRelocation(uint32_t index) {
    return relocations_[index];
  }

  Kernel *GetKernel(const std::string &name);

 private:
  int InitMetadata(llvm::ArrayRef<uint8_t> desc);
  const llvm::DTU::Kernel::Metadata &FindKernelMetadata(
      const std::string &name);

  int InitSymbolInfo(const llvm::object::ELFSymbolRef &sym,
                     rtcu_symbol_info_t &sym_info);
  int InitSectionInfo(const llvm::object::ELFSectionRef &elf_sec,
                      rtcu_section_info_t &sec_info);

  llvm::DTU::Metadata metadata_;
  std::vector<rtcu_segment_info_t> segments_;
  std::vector<rtcu_section_info_t> sections_;
  std::vector<rtcu_symbol_info_t> symbols_;
  std::vector<rtcu_relocation_info_t> relocations_;
  std::map<llvm::StringRef, uint32_t> symbols_name_to_index_;
  std::map<llvm::StringRef, Kernel*> kernels_;
  Data *raw_data_;
};

uint64_t QueryExecutableBufferSize(const char* ptr);

}  // namespace rtcu
