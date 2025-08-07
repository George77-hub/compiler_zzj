#include "rtcu_environment.hpp"

#include <fstream>

#include "clang/Basic/Version.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/VirtualFileSystem.h"

using namespace llvm;

namespace rtcu {

static std::string GetInstallationPathFromExecutable();

Environment::Environment() {
  SmallString<128> tops_path;
  SmallString<128> tops_include_path;
  SmallString<128> tops_lib_path;
  SmallString<128> tops_gcu_lib_path;
  SmallString<128> clang_path;
  SmallString<128> clang_include_path;
  SmallString<128> tops_builtin_func_include_path;
  SmallString<128> tops_bin_path;

  const char* env_tops_path = std::getenv("LLVM_PKG_DIR");
  if (env_tops_path) {
    tops_path = env_tops_path;
    llvm::sys::path::native(tops_path);
  } else {
    tops_path = GetInstallationPathFromExecutable();
  }
  tops_include_path = tops_path;
  llvm::sys::path::append(tops_include_path, "include");
  tops_lib_path = tops_path;
  llvm::sys::path::append(tops_lib_path, "lib");
  tops_gcu_lib_path = tops_path;
  llvm::sys::path::append(tops_gcu_lib_path, "lib", "DTU");
  clang_path = tops_path;
  llvm::sys::path::append(clang_path, "lib", "clang", CLANG_VERSION_STRING);
  clang_include_path = tops_path;
  llvm::sys::path::append(clang_include_path, "lib", "clang",
                          CLANG_VERSION_STRING, "include");
  tops_builtin_func_include_path = tops_path;
  llvm::sys::path::append(tops_builtin_func_include_path, "include",
                          "tops_wrapper");
  tops_bin_path = tops_path;
  llvm::sys::path::append(tops_bin_path, "bin");

  tops_path_ = std::string(tops_path);
  tops_include_path_ = std::string(tops_include_path);
  tops_lib_path_ = std::string(tops_lib_path);
  tops_gcu_lib_path_ = std::string(tops_gcu_lib_path);
  clang_path_ = std::string(clang_path);
  clang_include_path_ = std::string(clang_include_path);
  tops_builtin_func_include_path_ = std::string(tops_builtin_func_include_path);
  tops_bin_path_ = std::string(tops_bin_path);
}

Environment& Environment::Get() {
  static Environment instance;
  return instance;
}

const std::string& Environment::TopsPath() const { return tops_path_; }

const std::string& Environment::TopsIncludePath() const {
  return tops_include_path_;
}

const std::string& Environment::TopsLibPath() const { return tops_lib_path_; }

const std::string& Environment::TopsGcuLibPath() const {
  return tops_gcu_lib_path_;
}

const std::string& Environment::ClangPath() const { return clang_path_; }

const std::string& Environment::ClangIncludePath() const {
  return clang_include_path_;
}

const std::string& Environment::TopsBuiltinFuncIncludePath() const {
  return tops_builtin_func_include_path_;
}

const std::string& Environment::TopsBinPath() const { return tops_bin_path_; }

bool Environment::VerboseOption() const {
  char* verbose = getenv("RTCU_OPTS_VERBOSE");
  return (verbose && StringRef(verbose) != "0");
}

static StringRef stripGNUInstallLibDir(StringRef path) {
  StringRef parent_dir = llvm::sys::path::parent_path(path);
  StringRef parent_name = llvm::sys::path::filename(parent_dir);

  StringRef second_level_parent_dir = llvm::sys::path::parent_path(parent_dir);
  StringRef second_level_parent_name =
      llvm::sys::path::filename(second_level_parent_dir);

  if (parent_name == "lib") {
    parent_dir = llvm::sys::path::parent_path(parent_dir);
    parent_name = llvm::sys::path::filename(parent_dir);
  } else if (parent_name == "lib64") {
    parent_dir = llvm::sys::path::parent_path(parent_dir);
    parent_name = llvm::sys::path::filename(parent_dir);
  } else if (second_level_parent_name == "lib") {
    parent_dir = second_level_parent_dir;
  }

  return parent_dir;
}

static std::string GetInstallationPathFromExecutable() {
  std::string tops_path = "";

  std::ifstream proc_maps;
  proc_maps.open("/proc/self/maps", std::ifstream::in);
  if (!proc_maps.is_open() || !proc_maps.good()) {
    return tops_path;
  }

  std::string line;
  uintptr_t addr = reinterpret_cast<uintptr_t>(Environment::Get);
  while (std::getline(proc_maps, line)) {
    llvm::SmallVector<StringRef, 6> tokens;
    StringRef(line).split(tokens, ' ', -1 /* MaxSplit */,
                          false /* KeepEmpty */);

    unsigned long long lo_addr, hi_addr;
    if (llvm::consumeUnsignedInteger(tokens[0], 16 /* Radix */, lo_addr)) {
      return tops_path;
    }

    if (!tokens[0].consume_front("-")) {
      return tops_path;
    }

    if (llvm::consumeUnsignedInteger(tokens[0], 16 /* Radix */, hi_addr)) {
      return tops_path;
    }

    if ((addr >= lo_addr && addr <= hi_addr)) {
      StringRef path = tokens[5].ltrim();
      /* Not a mapped file or File path empty */
      if (tokens[4] == "0" || path == "") {
        return tops_path;
      }

      return stripGNUInstallLibDir(path).str();
    }
  }

  return tops_path;
}

}  // namespace rtcu
