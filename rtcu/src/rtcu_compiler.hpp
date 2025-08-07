#pragma once

#include <vector>
#if defined(__clang__)
  #pragma clang diagnostic push
  #pragma clang diagnostic ignored "-Wunused-but-set-variable"
#endif
#include "clang/Driver/Driver.h"
#if defined(__clang__)
  #pragma clang diagnostic pop
#endif
namespace rtcu {

class Compiler final {
 public:
  Compiler(llvm::raw_ostream &log = llvm::outs());
  Compiler(const Compiler &other) = delete;
  Compiler(Compiler *other) = delete;
  ~Compiler();

  int Invoke(std::vector<const char *> &args);
  int Exec(std::vector<const char *> &args);

 private:
  int Init();
  bool HasInit() { return clang_driver_ != nullptr; }

  llvm::IntrusiveRefCntPtr<clang::DiagnosticOptions> diag_opts_;
  std::unique_ptr<clang::DiagnosticsEngine> diag_engine_;
  std::unique_ptr<clang::driver::Driver> clang_driver_;
  llvm::raw_ostream &log_;
};

}  // namespace rtcu
