#include "rtcu_data.hpp"

#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Host.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Signals.h"
#include "llvm/Support/TargetRegistry.h"
#include "rtcu_object.hpp"

using namespace llvm;
using namespace llvm::sys;

namespace rtcu {

Data::Data(const std::string &name, rtcu_data_kind_t kind)
    : name_(name), kind_(kind) {}

Data::~Data() { kind_ = RTCU_DATA_KIND_UNDEF; }

void Data::SetContent(const char *data, size_t size) {
  buffer_ = MemoryBuffer::getMemBufferCopy(StringRef(data, size), "");
}

const char *Data::GetContent() const { return buffer_->getBufferStart(); }

size_t Data::GetSize() const { return buffer_->getBufferSize(); }

std::string Data::GetFilePath(const std::string &dir) {
  SmallString<256> ret(dir);
  path::append(ret, name_);
  ret.push_back('\0');

  return std::string(ret.begin(), ret.end());
}

int Data::ReadFile(const std::string &path) {
  auto buf_or_err = MemoryBuffer::getFile(path);
  if (std::error_code EC = buf_or_err.getError()) return -1;

  buffer_ = std::move(buf_or_err.get());

  return 0;
}

int Data::WriteFile(const std::string &path) {
  SmallString<128> dir(path);
  path::remove_filename(dir);

  if (fs::create_directories(dir)) {
    return -1;
  }

  std::error_code ec;
  raw_fd_ostream os(path, ec, fs::OF_None);
  if (ec) {
    return -1;
  }
  os << StringRef(GetContent(), GetSize());
  os.close();
  if (os.has_error()) return -1;

  return 0;
}

std::vector<Data *> GetDataListByKind(std::vector<Data *> input,
                                      rtcu_data_kind_t kind) {
  std::vector<Data *> ret;
  for (auto data : input) {
    if (data->GetKind() == kind) {
      ret.push_back(data);
    }
  }
  return ret;
}

}  // namespace rtcu
