#pragma once

#include <string>

#include "llvm/Support/ErrorOr.h"
#include "llvm/Support/DTUMetadata.h"
#include "rtcu.h"
#include "rtcu_object.hpp"

namespace rtcu {

class Executable;

class ArgInfo {
  friend class Kernel;

 public:
  uint32_t GetSize() const;
  uint32_t GetOffset() const;
  bool IsBuffer() const;
  bool IsValue() const;
  const std::string &GetName() const;

 private:
  ArgInfo(const llvm::DTU::Kernel::Arg::Metadata &arg);
  const llvm::DTU::Kernel::Arg::Metadata &metadata_;
};

class Kernel : public rtcu_kernel {
  friend class Executable;

 public:
  const rtcu_symbol_info_t &GetSymbol() const { return sym_; }
  Executable &GetExecutable() const { return exe_; }
  size_t GetNumArgs() const;
  ArgInfo GetArgInfo(int index) const;

 private:
  Kernel(Executable &exe, const rtcu_symbol_info_t &sym_info,
         const llvm::DTU::Kernel::Metadata &metadata);

  Executable &exe_;
  const rtcu_symbol_info_t &sym_;
  const llvm::DTU::Kernel::Metadata &metadata_;
};

}  // namespace rtcu
