#pragma once

#include <memory>
#include <mutex>
#include <string>

#include "rtcu.h"
#include "rtcu_object.hpp"

namespace llvm {
class MemoryBuffer;
}

namespace rtcu {

class Data final : public RefCountedObj<Data>, public rtcu_data {
 public:
  Data(const std::string &name, rtcu_data_kind_t kind = RTCU_DATA_KIND_UNDEF);
  Data(const Data &other) = delete;
  Data(Data *other) = delete;
  ~Data();

  rtcu_data_kind_t GetKind() const { return kind_; }

  void SetName(const std::string &name) { name_ = name; }
  const std::string &GetName() const { return name_; }

  void SetContent(const char *data, size_t size);
  const char *GetContent() const;
  size_t GetSize() const;

  std::string GetFilePath(const std::string &dir);
  int ReadFile(const std::string &path);
  int WriteFile(const std::string &path);

 private:
  std::unique_ptr<llvm::MemoryBuffer> buffer_;
  std::string name_;
  rtcu_data_kind_t kind_;
};

std::vector<Data *> GetDataListByKind(std::vector<Data *> input,
                                      rtcu_data_kind_t kind);

}  // namespace rtcu
