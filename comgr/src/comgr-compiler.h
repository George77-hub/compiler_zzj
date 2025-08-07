/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#ifndef COMGR_COMPILER_H
#define COMGR_COMPILER_H

#include "comgr.h"
#include "clang/Driver/Driver.h"
#include "clang/Frontend/TextDiagnosticPrinter.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/IR/DiagnosticPrinter.h"

namespace COMGR {

/// Manages executing Compiler-related actions.
///
/// @warning No more than one public method should be called on a constructed
/// object before it is destructed.
class DTUCompiler {
  struct DTUCompilerDiagnosticHandler : public llvm::DiagnosticHandler {
    DTUCompiler *Compiler = nullptr;

    DTUCompilerDiagnosticHandler(DTUCompiler *Compiler)
        : Compiler(Compiler) {}

    bool handleDiagnostics(const llvm::DiagnosticInfo &DI) override {
      assert(Compiler && "Compiler cannot be nullptr");
      unsigned Severity = DI.getSeverity();
      switch (Severity) {
      case llvm::DS_Error:
        Compiler->LogS << "ERROR: ";
        break;
      case llvm::DS_Warning:
        Compiler->LogS << "WARNING: ";
        break;
      case llvm::DS_Remark:
        Compiler->LogS << "REMARK: ";
        break;
      case llvm::DS_Note:
        Compiler->LogS << "NOTE: ";
        break;
      default:
        Compiler->LogS << "(Unknown DiagnosticInfo Severity): ";
        break;
      }
      llvm::DiagnosticPrinterRawOStream DP(Compiler->LogS);
      DI.print(DP);
      Compiler->LogS << "\n";
      return true;
    }
  };

  DataAction *ActionInfo;
  DataSet *InSet;
  tops_comgr_data_set_t OutSetT;
  /// User supplied target triple.
  std::string Triple;
  /// User supplied target CPU.
  std::string CPU;
  /// User supplied target DTU Arch.
  std::string DTUArch;
  std::string OffloadArch;
  /// ROCM include Path
  std::string ROCMIncludePath;
  /// TOPS and Clang Include Paths
  std::string TOPSIncludePath;
  std::string ClangIncludePath;
  std::string ClangIncludePath2;
  std::string ClangIncludePath3;
  std::string KernelRTIncludePath;
  std::string KernelRTLibPath;
  std::string KernelRTLibPath2;
  /// Perform out-of-process compilation.
  bool CompileOOP = false;
  /// Precompiled header file paths.
  llvm::SmallVector<llvm::SmallString<128>, 2> PrecompiledHeaders;
  /// Arguments common to all driver invocations in the current action.
  llvm::SmallVector<const char *, 128> Args;
  llvm::SmallString<128> TmpDir;
  llvm::SmallString<128> InputDir;
  llvm::SmallString<128> OutputDir;
  llvm::SmallString<128> IncludeDir;
  llvm::raw_ostream &LogS;
  /// Storage for other dynamic strings we need to include in Argv.
  llvm::BumpPtrAllocator Allocator;
  llvm::StringSaver Saver = Allocator;
  /// Whether we need to disable Clang's device-lib linking.
  bool NoGpuLib = true;

  tops_comgr_status_t createTmpDirs();
  tops_comgr_status_t removeTmpDirs();
  tops_comgr_status_t processFile(const char *InputFilePath,
                                 const char *OutputFilePath);
  /// Process each file in @c InSet individually, placing output in @c OutSet.
  tops_comgr_status_t processFiles(tops_comgr_data_kind_t OutputKind,
                                  const char *OutputSuffix);
  tops_comgr_status_t addIncludeFlags();
  tops_comgr_status_t addTargetIdentifierFlags(llvm::StringRef IdentStr,
                                              bool SrcToBC);
  tops_comgr_status_t addCompilationFlags();
  tops_comgr_status_t
  executeOutOfProcessTOPSCompilation(llvm::ArrayRef<const char *> Args);

  tops_comgr_status_t executeInProcessDriver(llvm::ArrayRef<const char *> Args);

public:
  DTUCompiler(DataAction *ActionInfo, DataSet *InSet, DataSet *OutSet,
                 llvm::raw_ostream &LogS);
  ~DTUCompiler();

  tops_comgr_status_t preprocessToSource();
  tops_comgr_status_t compileToBitcode(bool WithDeviceLibs = false);
  tops_comgr_status_t linkBitcodeToBitcode();
  tops_comgr_status_t codeGenBitcodeToRelocatable();
  tops_comgr_status_t codeGenBitcodeToAssembly();
  tops_comgr_status_t assembleToRelocatable();
  tops_comgr_status_t linkToRelocatable();
  tops_comgr_status_t linkToExecutable();
  tops_comgr_status_t compileToFatBin();

  tops_comgr_language_t getLanguage() const { return ActionInfo->Language; }
};
} // namespace COMGR

#endif
