#include "rtcu_kernel.hpp"

#include "llvm/BinaryFormat/Magic.h"
#include "llvm/Object/ELFTypes.h"
#include "rtcu_data.hpp"
#include "rtcu_executable.hpp"

using namespace llvm;
using namespace llvm::object;

namespace rtcu {

ArgInfo::ArgInfo(const llvm::DTU::Kernel::Arg::Metadata &arg)
    : metadata_(arg) {}

uint32_t ArgInfo::GetSize() const { return metadata_.mSize; }

uint32_t ArgInfo::GetOffset() const { return metadata_.mOffset; }

bool ArgInfo::IsBuffer() const {
  return metadata_.mValueKind == DTU::ValueKind::GlobalBuffer;
}

bool ArgInfo::IsValue() const {
  return metadata_.mValueKind == DTU::ValueKind::ByValue;
}

const std::string &ArgInfo::GetName() const { return metadata_.mName; }

Kernel::Kernel(Executable &exe, const rtcu_symbol_info_t &sym,
               const llvm::DTU::Kernel::Metadata &metadata)
    : exe_(exe), sym_(sym), metadata_(metadata) {
  assert(sym.is_kernel);
}

size_t Kernel::GetNumArgs() const { return metadata_.mArgs.size(); }

ArgInfo Kernel::GetArgInfo(int index) const {
  return ArgInfo(metadata_.mArgs[index]);
}

}  // namespace rtcu
