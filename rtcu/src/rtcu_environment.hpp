#pragma once

#include <string>

namespace rtcu {

class Environment {
 public:
  static Environment& Get();

  const std::string& TopsPath() const;
  const std::string& TopsIncludePath() const;
  const std::string& TopsLibPath() const;
  const std::string& TopsGcuLibPath() const;
  const std::string& ClangPath() const;
  const std::string& ClangIncludePath() const;
  const std::string& TopsBuiltinFuncIncludePath() const;
  const std::string& TopsBinPath() const;
  bool VerboseOption() const;

 private:
  Environment();
  Environment(const Environment&) = delete;
  Environment& operator=(const Environment&) = delete;

  std::string tops_path_;
  std::string tops_include_path_;
  std::string tops_lib_path_;
  std::string tops_gcu_lib_path_;
  std::string clang_path_;
  std::string clang_include_path_;
  std::string tops_builtin_func_include_path_;
  std::string tops_bin_path_;
};

}  // namespace rtcu
