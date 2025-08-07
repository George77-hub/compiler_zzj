/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#include "comgr-env.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/VirtualFileSystem.h"

#include <fstream>
#include <stdlib.h>

using namespace llvm;

namespace COMGR {
namespace env {

bool shouldSaveTemps() {
  static char *SaveTemps = getenv("TOPS_COMGR_SAVE_TEMPS");
  return SaveTemps && StringRef(SaveTemps) != "0";
}

Optional<StringRef> getRedirectLogs() {
  static char *RedirectLogs = getenv("TOPS_COMGR_REDIRECT_LOGS");
  if (!RedirectLogs || StringRef(RedirectLogs) == "0")
    return None;
  return StringRef(RedirectLogs);
}

bool needTimeStatistics() {
  static char *TimeStatistics = getenv("TOPS_COMGR_TIME_STATISTICS");
  return TimeStatistics && StringRef(TimeStatistics) != "0";
}

bool shouldEmitVerboseLogs() {
  static char *VerboseLogs = getenv("TOPS_COMGR_EMIT_VERBOSE_LOGS");
  return VerboseLogs && StringRef(VerboseLogs) != "0";
}

StringRef StripGNUInstallLibDir(StringRef Path) {
  // Comgr library may be installed under lib or lib64 or
  // lib/<multiarch-tuple> on Debian.
  StringRef ParentDir = llvm::sys::path::parent_path(Path);
  StringRef ParentName = llvm::sys::path::filename(ParentDir);

  StringRef SecondLevelParentDir = llvm::sys::path::parent_path(ParentDir);
  StringRef SecondLevelParentName =
      llvm::sys::path::filename(SecondLevelParentDir);

  if (ParentName == "lib") {
    ParentDir = llvm::sys::path::parent_path(ParentDir);
    ParentName = llvm::sys::path::filename(ParentDir);
  } else if (ParentName == "lib64") {
    ParentDir = llvm::sys::path::parent_path(ParentDir);
    ParentName = llvm::sys::path::filename(ParentDir);
  } else if (SecondLevelParentName == "lib") {
    ParentDir = SecondLevelParentDir;
  }

  return ParentDir;
}

std::string getComgrInstallPathFromExecutable() {
  std::string ROCMPath = "";

#if !defined(_WIN32) && !defined(_WIN64)
  std::ifstream ProcMaps;
  ProcMaps.open("/proc/self/maps", std::ifstream::in);
  if (!ProcMaps.is_open() || !ProcMaps.good()) {
    return ROCMPath;
  }

  std::string Line;
  uintptr_t Address = reinterpret_cast<uintptr_t>(getROCMPath);
  while (std::getline(ProcMaps, Line)) {
    llvm::SmallVector<StringRef, 6> Tokens;
    StringRef(Line).split(Tokens, ' ', -1 /* MaxSplit */,
                          false /* KeepEmpty */);

    unsigned long long LowAddress, HighAddress;
    if (llvm::consumeUnsignedInteger(Tokens[0], 16 /* Radix */, LowAddress)) {
      return ROCMPath;
    }

    if (!Tokens[0].consume_front("-")) {
      return ROCMPath;
    }

    if (llvm::consumeUnsignedInteger(Tokens[0], 16 /* Radix */, HighAddress)) {
      return ROCMPath;
    }

    if ((Address >= LowAddress && Address <= HighAddress)) {
      StringRef Path = Tokens[5].ltrim();
      /* Not a mapped file or File path empty */
      if (Tokens[4] == "0" || Path == "") {
        return ROCMPath;
      }

      return StripGNUInstallLibDir(Path).str();
    }
  }
#endif

  return ROCMPath;
}

class InstallationDetector {
public:
  InstallationDetector(StringRef ROCmPath, bool isComgrPath)
      : ROCmInstallPath(ROCmPath) {}

  const StringRef getROCmPath() const { return ROCmInstallPath; }
  void setROCmInstallPath(StringRef Path) { ROCmInstallPath = Path; }

  virtual SmallString<128> getLLVMPathImpl() {
    SmallString<128> LLVMPath = getROCmPath();
    return LLVMPath;
  }

  virtual SmallString<128> getKERNELRTPathImpl() {
    SmallString<128> KERNELRTPath = getROCmPath();
    return KERNELRTPath;
  }

  virtual SmallString<128> getTOPSPathImpl() {
    SmallString<128> TOPSPath = getROCmPath();
    return TOPSPath;
  }

  StringRef getLLVMPath() {
    static const char *EnvLLVMPath = std::getenv("LLVM_PATH");
    if (EnvLLVMPath) {
      return EnvLLVMPath;
    }

    if (LLVMInstallationPath.empty()) {
      LLVMInstallationPath = getLLVMPathImpl();
    }

    return LLVMInstallationPath;
  }

  StringRef getKERNELRTPath() {
    static const char *EnvKERNELRTPath = std::getenv("KERNEL_RT_PATH");
    if (EnvKERNELRTPath) {
      return EnvKERNELRTPath;
    }

    if (KERNELRTInstallationPath.empty()) {
      KERNELRTInstallationPath = getKERNELRTPathImpl();
    }

    return KERNELRTInstallationPath;
  }

  StringRef getTOPSPath() {
    static const char *EnvTOPSPath = std::getenv("TOPS_PATH");
    if (EnvTOPSPath) {
      return EnvTOPSPath;
    }

    if (TOPSInstallationPath.empty()) {
      TOPSInstallationPath = getTOPSPathImpl();
    }

    return TOPSInstallationPath;
  }

  SmallString<128> getSiblingDirWithPrefix(StringRef DirName,
                                           StringRef Prefix) {
    StringRef ParentDir = llvm::sys::path::parent_path(DirName);
    std::error_code EC;

    for (sys::fs::directory_iterator Dir(ParentDir, EC), DirEnd;
         Dir != DirEnd && !EC; Dir.increment(EC)) {
      const StringRef Path = llvm::sys::path::filename(Dir->path());
      if (Path.startswith(Prefix)) {
        return StringRef(Dir->path());
      }
    }

    return SmallString<128>();
  }

private:
  SmallString<128> ROCmInstallPath;
  SmallString<128> TOPSInstallationPath;
  SmallString<128> LLVMInstallationPath;
  SmallString<128> KERNELRTInstallationPath;
};

// If the ROCmInstallPath is Spack based it should be in the format
// rocm-cmake-${rocm-version}-${hash}. Detect corresponding LLVM and TOPS
// Paths existing at the same level at ROCM. It should be in the format
// llvm-dtu-${rocm-version}-${hash} and tops-${rocm-version}-${hash}.
class SpackInstallationDetector : public InstallationDetector {
public:
  SpackInstallationDetector(StringRef Path, bool isComgrPath)
      : InstallationDetector(Path, isComgrPath) {
    if (isComgrPath) {
      auto ROCmInstallPath = getSiblingDirWithPrefix(Path, "rocm-cmake-");
      setROCmInstallPath(ROCmInstallPath);
    }
  }

  virtual SmallString<128> getLLVMPathImpl() override {
    return getSiblingDirWithPrefix(getROCmPath(), "llvm-dtu-");
  }

  virtual SmallString<128> getKERNELRTPathImpl() override {
    return getSiblingDirWithPrefix(getROCmPath(), "kernel-rt-");
  }

  virtual SmallString<128> getTOPSPathImpl() override {
    return getSiblingDirWithPrefix(getROCmPath(), "tops-");
  }
};

InstallationDetector *CreatePathDetector(StringRef Path,
                                         bool isComgrPath = false) {
  StringRef DirName = llvm::sys::path::filename(Path);
  if ((!isComgrPath && DirName.startswith("rocm-cmake-")) ||
      (isComgrPath && DirName.startswith("comgr-"))) {
    return new SpackInstallationDetector(Path, isComgrPath);
  }

  return new InstallationDetector(Path, isComgrPath);
}

InstallationDetector *getDetectorImpl() {
  SmallString<128> CAPSInstallPath;

  static const char *EnvCAPSPath = std::getenv("CAPS_HOME");
  if (EnvCAPSPath) {
    CAPSInstallPath = EnvCAPSPath;
  }

  InstallationDetector *Detector;
  if (CAPSInstallPath == "") {
    std::string ComgrInstallationPath = getComgrInstallPathFromExecutable();
    Detector =
        CreatePathDetector(ComgrInstallationPath, true /* isComgrPath */);
  } else {
    Detector = CreatePathDetector(CAPSInstallPath);
  }

  return Detector;
}

InstallationDetector *getDetector() {
  static InstallationDetector *Detector = getDetectorImpl();
  return Detector;
}

llvm::StringRef getROCMPath() { return getDetector()->getROCmPath(); }

llvm::StringRef getTOPSPath() { return getDetector()->getTOPSPath(); }

llvm::StringRef getLLVMPath() { return getDetector()->getLLVMPath(); }

llvm::StringRef getKERNELRTPath() { return getDetector()->getKERNELRTPath(); }

} // namespace env
} // namespace COMGR

