#include "rtcu_compiler.hpp"

#include "clang/Basic/Stack.h"
#include "clang/Basic/TargetOptions.h"
#include "clang/CodeGen/ObjectFilePCHContainerOperations.h"
#include "clang/Config/config.h"
#include "clang/Driver/Compilation.h"
#include "clang/Driver/DriverDiagnostic.h"
#include "clang/Driver/Job.h"
#include "clang/Driver/Options.h"
#include "clang/Driver/Tool.h"
#include "clang/Driver/ToolChain.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/CompilerInvocation.h"
#include "clang/Frontend/FrontendDiagnostic.h"
#include "clang/Frontend/TextDiagnosticBuffer.h"
#include "clang/Frontend/TextDiagnosticPrinter.h"
#include "clang/Frontend/Utils.h"
#include "clang/FrontendTool/Utils.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Bitcode/BitcodeReader.h"
#include "llvm/Bitcode/BitcodeWriter.h"
#include "llvm/Config/llvm-config.h"
#include "llvm/IR/AutoUpgrade.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/IR/DiagnosticPrinter.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Verifier.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/LinkAllPasses.h"
#include "llvm/Linker/Linker.h"
#include "llvm/MC/MCAsmBackend.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCCodeEmitter.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCObjectFileInfo.h"
#include "llvm/MC/MCObjectWriter.h"
#include "llvm/MC/MCParser/MCAsmParser.h"
#include "llvm/MC/MCParser/MCTargetAsmParser.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/MCTargetOptions.h"
#include "llvm/Option/Arg.h"
#include "llvm/Option/ArgList.h"
#include "llvm/Option/OptTable.h"
#include "llvm/Option/Option.h"
#include "llvm/Support/BuryPointer.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Compiler.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/ManagedStatic.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Process.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/Signals.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/TargetRegistry.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/TimeProfiler.h"
#include "llvm/Support/Timer.h"
#include "llvm/Support/VirtualFileSystem.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Transforms/IPO/Internalize.h"
#include "rtcu_environment.hpp"

using namespace llvm;
using namespace llvm::opt;
using namespace llvm::sys;
using namespace clang;
using namespace clang::driver;
using namespace clang::driver::options;

namespace rtcu {

static int cc1Main(SmallVectorImpl<const char *> &argv);

Compiler::Compiler(llvm::raw_ostream &log) : log_(log) {}

Compiler::~Compiler() {}

int Compiler::Init() {
  if (HasInit()) return 0;

  if (llvm::sys::Process::FixupStandardFileDescriptors()) return -1;

  llvm::InitializeAllTargets();

  diag_opts_ = new DiagnosticOptions();

  TextDiagnosticPrinter *diag_client =
      new TextDiagnosticPrinter(log_, &*diag_opts_);

  IntrusiveRefCntPtr<DiagnosticIDs> diag_id(new DiagnosticIDs());

  diag_engine_ = std::unique_ptr<DiagnosticsEngine>(
      new DiagnosticsEngine(diag_id, &*diag_opts_, diag_client));

  ProcessWarningOptions(*diag_engine_, diag_engine_->getDiagnosticOptions(),
                        /*ReportDiags=*/false);

  auto llvm_bin_path = Environment::Get().TopsBinPath();
  clang_driver_.reset(new Driver(llvm_bin_path + "/clang++",
                                 llvm::sys::getDefaultTargetTriple(),
                                 *diag_engine_));
  clang_driver_->setInstalledDir(llvm_bin_path);
  clang_driver_->setTitle("Runtime Code Utility");
  clang_driver_->setCheckInputsExist(false);
  clang_driver_->CC1Main = &cc1Main;

  return 0;
}

int Compiler::Invoke(std::vector<const char *> &args) {
  if (Init()) return -1;

  std::string cmd = Environment::Get().TopsBinPath() + "/clang";
  args.insert(args.begin(), cmd.c_str());
  auto argv = llvm::ArrayRef<const char *>(args.data(), args.size());

  std::unique_ptr<Compilation> C(clang_driver_->BuildCompilation(argv));
  int ret = -1;
  if (C && !C->containsError()) {
    if (Environment::Get().VerboseOption()) {
      log_ << "\nCompilation Information Start\n";
      log_ << "Raw Arguments:";
      for (auto arg : argv) {
        log_ << std::string(arg) << " ";
      }
      log_ << "\nJobs:";
      C->getJobs().Print(log_, "\n", true);
      log_ << "Compilation Information End\n";
    }

    SmallVector<std::pair<int, const Command *>, 4> failing_commands;
    ret = clang_driver_->ExecuteCompilation(*C, failing_commands);

    for (const auto &P : failing_commands) {
      int command_ret = P.first;
      const Command *failing_command = P.second;
      if (!ret) ret = command_ret;

      // If result status is < 0, then the driver command signalled an error.
      // If result status is 70, then the driver command reported a fatal error.
      // On Windows, abort will return an exit code of 3.  In these cases,
      // generate additional diagnostic information if possible.
      bool diagnose_crash = command_ret < 0 || command_ret == 70;
      if (diagnose_crash) {
        clang_driver_->generateCompilationDiagnostics(*C, *failing_command);
        break;
      }
    }
  }

  diag_engine_->getClient()->finish();

  return ret;
}

int Compiler::Exec(std::vector<const char *> &args) {
  if (Init()) return -1;

  auto argv = llvm::ArrayRef<const char *>(args.data(), args.size());
  std::string cmd = Environment::Get().TopsBinPath() + "/clang";
  std::vector<StringRef> cmd_args;
  cmd_args.push_back(cmd);
  for (unsigned I = 0, E = argv.size(); I != E; ++I) {
    if (strcmp(argv[I], "-llvm-path") == 0) {
      ++I;
      if (I == E) {
        log_ << "Error: -llvm-path option misses argument.\n";
        return -1;
      }
      cmd = (Twine(argv[I]) + "/bin/clang").str();
      cmd_args[0] = cmd;

    } else
      cmd_args.push_back(argv[I]);
  }

  std::vector<Optional<StringRef>> redirects;
  std::string err_msg;
  int ret = sys::ExecuteAndWait(cmd, cmd_args,
                                /*env=*/None, redirects, /*secondsToWait=*/0,
                                /*memoryLimit=*/0, &err_msg);
  log_ << err_msg;
  return ret;
}

namespace {
struct AssemblerInvocation {
  std::string Triple;
  std::string CPU;
  std::vector<std::string> Features;
  std::vector<std::string> SymbolDefs;
  std::vector<std::string> IncludePaths;
  unsigned NoInitialTextSection : 1;
  unsigned SaveTemporaryLabels : 1;
  unsigned GenDwarfForAssembly : 1;
  unsigned RelaxELFRelocations : 1;
  unsigned DwarfVersion;
  std::string DwarfDebugFlags;
  std::string DwarfDebugProducer;
  std::string DebugCompilationDir;
  std::map<const std::string, const std::string> DebugPrefixMap;
  llvm::DebugCompressionType CompressDebugSections =
      llvm::DebugCompressionType::None;
  std::string MainFileName;
  std::string SplitDwarfOutput;
  std::string InputFile;
  std::vector<std::string> LLVMArgs;
  std::string OutputPath;
  enum FileType {
    FT_Asm,   ///< Assembly (.s) output, transliterate mode.
    FT_Null,  ///< No output, for timing purposes.
    FT_Obj    ///< Object file output.
  };
  FileType OutputType;
  unsigned ShowHelp : 1;
  unsigned ShowVersion : 1;
  unsigned OutputAsmVariant;
  unsigned ShowEncoding : 1;
  unsigned ShowInst : 1;
  unsigned RelaxAll : 1;
  unsigned NoExecStack : 1;
  unsigned FatalWarnings : 1;
  unsigned NoWarn : 1;
  unsigned IncrementalLinkerCompatible : 1;
  unsigned EmbedBitcode : 1;
  std::string RelocationModel;
  std::string TargetABI;

 public:
  AssemblerInvocation() {
    Triple = "";
    NoInitialTextSection = 0;
    InputFile = "-";
    OutputPath = "-";
    OutputType = FT_Asm;
    OutputAsmVariant = 0;
    ShowInst = 0;
    ShowEncoding = 0;
    RelaxAll = 0;
    NoExecStack = 0;
    FatalWarnings = 0;
    NoWarn = 0;
    IncrementalLinkerCompatible = 0;
    DwarfVersion = 0;
    EmbedBitcode = 0;
  }

  static bool CreateFromArgs(AssemblerInvocation &Opts,
                             llvm::ArrayRef<const char *> Argv,
                             clang::DiagnosticsEngine &Diags) {
    bool success = true;

    // Parse the arguments.
    const OptTable &opt_tbl = getDriverOptTable();

    const unsigned included_flags_bitmask = options::CC1AsOption;
    unsigned missing_arg_index, missing_arg_count;
    InputArgList Args = opt_tbl.ParseArgs(
        Argv, missing_arg_index, missing_arg_count, included_flags_bitmask);

    // Check for missing argument error.
    if (missing_arg_count) {
      Diags.Report(diag::err_drv_missing_argument)
          << Args.getArgString(missing_arg_index) << missing_arg_count;
      success = false;
    }

    // Issue errors on unknown arguments.
    for (const Arg *A : Args.filtered(OPT_UNKNOWN)) {
      auto ArgString = A->getAsString(Args);
      std::string Nearest;
      if (opt_tbl.findNearest(ArgString, Nearest, included_flags_bitmask) > 1)
        Diags.Report(diag::err_drv_unknown_argument) << ArgString;
      else
        Diags.Report(diag::err_drv_unknown_argument_with_suggestion)
            << ArgString << Nearest;
      success = false;
    }

    // Construct the invocation.

    // Target Options
    Opts.Triple = llvm::Triple::normalize(Args.getLastArgValue(OPT_triple));
    Opts.CPU = std::string(Args.getLastArgValue(OPT_target_cpu));
    Opts.Features = Args.getAllArgValues(OPT_target_feature);

    // Use the default target triple if unspecified.
    if (Opts.Triple.empty()) Opts.Triple = llvm::sys::getDefaultTargetTriple();

    // Language Options
    Opts.IncludePaths = Args.getAllArgValues(OPT_I);
    Opts.NoInitialTextSection = Args.hasArg(OPT_n);
    Opts.SaveTemporaryLabels = Args.hasArg(OPT_msave_temp_labels);
    // Any DebugInfoKind implies GenDwarfForAssembly.
    Opts.GenDwarfForAssembly = Args.hasArg(OPT_debug_info_kind_EQ);

    if (const Arg *A = Args.getLastArg(OPT_compress_debug_sections,
                                       OPT_compress_debug_sections_EQ)) {
      if (A->getOption().getID() == OPT_compress_debug_sections) {
        // TODO: be more clever about the compression type auto-detection
        Opts.CompressDebugSections = llvm::DebugCompressionType::GNU;
      } else {
        Opts.CompressDebugSections =
            llvm::StringSwitch<llvm::DebugCompressionType>(A->getValue())
                .Case("none", llvm::DebugCompressionType::None)
                .Case("zlib", llvm::DebugCompressionType::Z)
                .Case("zlib-gnu", llvm::DebugCompressionType::GNU)
                .Default(llvm::DebugCompressionType::None);
      }
    }

    Opts.RelaxELFRelocations = Args.hasArg(OPT_mrelax_relocations);
    Opts.DwarfVersion =
        getLastArgIntValue(Args, OPT_dwarf_version_EQ, 2, Diags);
    Opts.DwarfDebugFlags =
        std::string(Args.getLastArgValue(OPT_dwarf_debug_flags));
    Opts.DwarfDebugProducer =
        std::string(Args.getLastArgValue(OPT_dwarf_debug_producer));
    Opts.DebugCompilationDir =
        std::string(Args.getLastArgValue(OPT_fdebug_compilation_dir));
    Opts.MainFileName = std::string(Args.getLastArgValue(OPT_main_file_name));

    for (const auto &Arg : Args.getAllArgValues(OPT_fdebug_prefix_map_EQ)) {
      auto Split = StringRef(Arg).split('=');
      Opts.DebugPrefixMap.insert(
          {std::string(Split.first), std::string(Split.second)});
    }

    // Frontend Options
    if (Args.hasArg(OPT_INPUT)) {
      bool First = true;
      for (const Arg *A : Args.filtered(OPT_INPUT)) {
        if (First) {
          Opts.InputFile = A->getValue();
          First = false;
        } else {
          Diags.Report(diag::err_drv_unknown_argument) << A->getAsString(Args);
          success = false;
        }
      }
    }
    Opts.LLVMArgs = Args.getAllArgValues(OPT_mllvm);
    Opts.OutputPath = std::string(Args.getLastArgValue(OPT_o));
    Opts.SplitDwarfOutput =
        std::string(Args.getLastArgValue(OPT_split_dwarf_output));
    if (Arg *A = Args.getLastArg(OPT_filetype)) {
      StringRef Name = A->getValue();
      unsigned OutputType = StringSwitch<unsigned>(Name)
                                .Case("asm", FT_Asm)
                                .Case("null", FT_Null)
                                .Case("obj", FT_Obj)
                                .Default(~0U);
      if (OutputType == ~0U) {
        Diags.Report(diag::err_drv_invalid_value)
            << A->getAsString(Args) << Name;
        success = false;
      } else
        Opts.OutputType = FileType(OutputType);
    }
    Opts.ShowHelp = Args.hasArg(OPT_help);
    Opts.ShowVersion = Args.hasArg(OPT_version);

    // Transliterate Options
    Opts.OutputAsmVariant =
        getLastArgIntValue(Args, OPT_output_asm_variant, 0, Diags);
    Opts.ShowEncoding = Args.hasArg(OPT_show_encoding);
    Opts.ShowInst = Args.hasArg(OPT_show_inst);

    // Assemble Options
    Opts.RelaxAll = Args.hasArg(OPT_mrelax_all);
    Opts.NoExecStack = Args.hasArg(OPT_mno_exec_stack);
    Opts.FatalWarnings = Args.hasArg(OPT_massembler_fatal_warnings);
    Opts.NoWarn = Args.hasArg(OPT_massembler_no_warn);
    Opts.RelocationModel =
        std::string(Args.getLastArgValue(OPT_mrelocation_model, "pic"));
    Opts.TargetABI = std::string(Args.getLastArgValue(OPT_target_abi));
    Opts.IncrementalLinkerCompatible =
        Args.hasArg(OPT_mincremental_linker_compatible);
    Opts.SymbolDefs = Args.getAllArgValues(OPT_defsym);

    // EmbedBitcode Option. If -fembed-bitcode is enabled, set the flag.
    // EmbedBitcode behaves the same for all embed options for assembly files.
    if (auto *A = Args.getLastArg(OPT_fembed_bitcode_EQ)) {
      Opts.EmbedBitcode = llvm::StringSwitch<unsigned>(A->getValue())
                              .Case("all", 1)
                              .Case("bitcode", 1)
                              .Case("marker", 1)
                              .Default(0);
    }

    return success;
  }
};

static std::unique_ptr<raw_fd_ostream> getOutputStream(StringRef Path,
                                                       DiagnosticsEngine &Diags,
                                                       bool Binary) {
  // Make sure that the Out file gets unlinked from the disk if we get a
  // SIGINT.
  if (Path != "-") sys::RemoveFileOnSignal(Path);

  std::error_code EC;
  auto Out = std::make_unique<raw_fd_ostream>(
      Path, EC, (Binary ? sys::fs::OF_None : sys::fs::OF_Text));
  if (EC) {
    Diags.Report(diag::err_fe_unable_to_open_output) << Path << EC.message();
    return nullptr;
  }

  return Out;
}

static bool ExecuteAssemblerInvocation(AssemblerInvocation &Opts,
                                       clang::DiagnosticsEngine &Diags) {
  // Get the target specific parser.
  std::string Error;
  const Target *TheTarget = TargetRegistry::lookupTarget(Opts.Triple, Error);
  if (!TheTarget)
    return Diags.Report(diag::err_target_unknown_triple) << Opts.Triple;

  ErrorOr<std::unique_ptr<MemoryBuffer>> Buffer =
      MemoryBuffer::getFileOrSTDIN(Opts.InputFile);

  if (std::error_code EC = Buffer.getError()) {
    Error = EC.message();
    return Diags.Report(diag::err_fe_error_reading) << Opts.InputFile;
  }

  SourceMgr SrcMgr;

  // Tell SrcMgr about this buffer, which is what the parser will pick up.
  unsigned BufferIndex = SrcMgr.AddNewSourceBuffer(std::move(*Buffer), SMLoc());

  // Record the location of the include directories so that the lexer can find
  // it later.
  SrcMgr.setIncludeDirs(Opts.IncludePaths);

  std::unique_ptr<MCRegisterInfo> MRI(TheTarget->createMCRegInfo(Opts.Triple));
  assert(MRI && "Unable to create target register info!");

  MCTargetOptions MCOptions;
  std::unique_ptr<MCAsmInfo> MAI(
      TheTarget->createMCAsmInfo(*MRI, Opts.Triple, MCOptions));
  assert(MAI && "Unable to create target asm info!");

  // Ensure MCAsmInfo initialization occurs before any use, otherwise sections
  // may be created with a combination of default and explicit settings.
  MAI->setCompressDebugSections(Opts.CompressDebugSections);

  MAI->setRelaxELFRelocations(Opts.RelaxELFRelocations);

  bool IsBinary = Opts.OutputType == AssemblerInvocation::FT_Obj;
  if (Opts.OutputPath.empty()) Opts.OutputPath = "-";
  std::unique_ptr<raw_fd_ostream> FDOS =
      getOutputStream(Opts.OutputPath, Diags, IsBinary);
  if (!FDOS) return true;
  std::unique_ptr<raw_fd_ostream> DwoOS;
  if (!Opts.SplitDwarfOutput.empty())
    DwoOS = getOutputStream(Opts.SplitDwarfOutput, Diags, IsBinary);

  // FIXME: This is not pretty. MCContext has a ptr to MCObjectFileInfo and
  // MCObjectFileInfo needs a MCContext reference in order to initialize itself.
  std::unique_ptr<MCObjectFileInfo> MOFI(new MCObjectFileInfo());

  MCContext Ctx(MAI.get(), MRI.get(), MOFI.get(), &SrcMgr, &MCOptions);

  bool PIC = false;
  if (Opts.RelocationModel == "static") {
    PIC = false;
  } else if (Opts.RelocationModel == "pic") {
    PIC = true;
  } else {
    assert(Opts.RelocationModel == "dynamic-no-pic" && "Invalid PIC model!");
    PIC = false;
  }

  MOFI->InitMCObjectFileInfo(Triple(Opts.Triple), PIC, Ctx);
  if (Opts.SaveTemporaryLabels) Ctx.setAllowTemporaryLabels(false);
  if (Opts.GenDwarfForAssembly) Ctx.setGenDwarfForAssembly(true);
  if (!Opts.DwarfDebugFlags.empty())
    Ctx.setDwarfDebugFlags(StringRef(Opts.DwarfDebugFlags));
  if (!Opts.DwarfDebugProducer.empty())
    Ctx.setDwarfDebugProducer(StringRef(Opts.DwarfDebugProducer));
  if (!Opts.DebugCompilationDir.empty())
    Ctx.setCompilationDir(Opts.DebugCompilationDir);
  else {
    // If no compilation dir is set, try to use the current directory.
    SmallString<128> CWD;
    if (!sys::fs::current_path(CWD)) Ctx.setCompilationDir(CWD);
  }
  if (!Opts.DebugPrefixMap.empty())
    for (const auto &KV : Opts.DebugPrefixMap)
      Ctx.addDebugPrefixMapEntry(KV.first, KV.second);
  if (!Opts.MainFileName.empty())
    Ctx.setMainFileName(StringRef(Opts.MainFileName));
  Ctx.setDwarfVersion(Opts.DwarfVersion);
  if (Opts.GenDwarfForAssembly)
    Ctx.setGenDwarfRootFile(Opts.InputFile,
                            SrcMgr.getMemoryBuffer(BufferIndex)->getBuffer());

  // Build up the feature string from the target feature list.
  std::string FS;
  if (!Opts.Features.empty()) {
    FS = Opts.Features[0];
    for (unsigned i = 1, e = Opts.Features.size(); i != e; ++i)
      FS += "," + Opts.Features[i];
  }

  std::unique_ptr<MCStreamer> Str;

  std::unique_ptr<MCInstrInfo> MCII(TheTarget->createMCInstrInfo());
  std::unique_ptr<MCSubtargetInfo> STI(
      TheTarget->createMCSubtargetInfo(Opts.Triple, Opts.CPU, FS));

  raw_pwrite_stream *Out = FDOS.get();
  std::unique_ptr<buffer_ostream> BOS;

  MCOptions.MCNoWarn = Opts.NoWarn;
  MCOptions.MCFatalWarnings = Opts.FatalWarnings;
  MCOptions.ABIName = Opts.TargetABI;

  // FIXME: There is a bit of code duplication with addPassesToEmitFile.
  if (Opts.OutputType == AssemblerInvocation::FT_Asm) {
    MCInstPrinter *IP = TheTarget->createMCInstPrinter(
        llvm::Triple(Opts.Triple), Opts.OutputAsmVariant, *MAI, *MCII, *MRI);

    std::unique_ptr<MCCodeEmitter> CE;
    if (Opts.ShowEncoding)
      CE.reset(TheTarget->createMCCodeEmitter(*MCII, *MRI, Ctx));
    std::unique_ptr<MCAsmBackend> MAB(
        TheTarget->createMCAsmBackend(*STI, *MRI, MCOptions));

    auto FOut = std::make_unique<formatted_raw_ostream>(*Out);
    Str.reset(TheTarget->createAsmStreamer(
        Ctx, std::move(FOut), /*asmverbose*/ true,
        /*useDwarfDirectory*/ true, IP, std::move(CE), std::move(MAB),
        Opts.ShowInst));
  } else if (Opts.OutputType == AssemblerInvocation::FT_Null) {
    Str.reset(createNullStreamer(Ctx));
  } else {
    assert(Opts.OutputType == AssemblerInvocation::FT_Obj &&
           "Invalid file type!");
    if (!FDOS->supportsSeeking()) {
      BOS = std::make_unique<buffer_ostream>(*FDOS);
      Out = BOS.get();
    }

    std::unique_ptr<MCCodeEmitter> CE(
        TheTarget->createMCCodeEmitter(*MCII, *MRI, Ctx));
    std::unique_ptr<MCAsmBackend> MAB(
        TheTarget->createMCAsmBackend(*STI, *MRI, MCOptions));
    std::unique_ptr<MCObjectWriter> OW =
        DwoOS ? MAB->createDwoObjectWriter(*Out, *DwoOS)
              : MAB->createObjectWriter(*Out);

    Triple T(Opts.Triple);
    Str.reset(TheTarget->createMCObjectStreamer(
        T, Ctx, std::move(MAB), std::move(OW), std::move(CE), *STI,
        Opts.RelaxAll, Opts.IncrementalLinkerCompatible,
        /*DWARFMustBeAtTheEnd*/ true));
    Str.get()->InitSections(Opts.NoExecStack);
  }

  // Assembly to object compilation should leverage assembly info.
  Str->setUseAssemblerInfoForParsing(true);

  bool Failed = false;

  std::unique_ptr<MCAsmParser> Parser(
      createMCAsmParser(SrcMgr, Ctx, *Str.get(), *MAI));

  // FIXME: init MCTargetOptions from sanitizer flags here.
  std::unique_ptr<MCTargetAsmParser> TAP(
      TheTarget->createMCAsmParser(*STI, *Parser, *MCII, MCOptions));
  if (!TAP)
    Failed = Diags.Report(diag::err_target_unknown_triple) << Opts.Triple;

  // Set values for symbols, if any.
  for (auto &S : Opts.SymbolDefs) {
    auto Pair = StringRef(S).split('=');
    auto Sym = Pair.first;
    auto Val = Pair.second;
    int64_t Value = 0;
    // We have already error checked this in the driver.
    Val.getAsInteger(0, Value);
    Ctx.setSymbolValue(Parser->getStreamer(), Sym, Value);
  }

  if (!Failed) {
    Parser->setTargetParser(*TAP.get());
    Failed = Parser->Run(Opts.NoInitialTextSection);
  }

  // Close Streamer first.
  // It might have a reference to the output stream.
  Str.reset();
  // Close the output stream early.
  BOS.reset();
  FDOS.reset();

  // Delete output file if there were errors.
  if (Failed) {
    if (Opts.OutputPath != "-") sys::fs::remove(Opts.OutputPath);
    if (!Opts.SplitDwarfOutput.empty() && Opts.SplitDwarfOutput != "-")
      sys::fs::remove(Opts.SplitDwarfOutput);
  }

  return Failed;
}

}  // namespace

static void llvmErrorHandler(void *user_data, const std::string &message,
                             bool gen_crash_diag) {
  DiagnosticsEngine &diags = *static_cast<DiagnosticsEngine *>(user_data);
  diags.Report(diag::err_fe_error_backend) << message;
  exit(1);
}

static inline DiagnosticOptions *createAndPopulateDiagOpts(
    ArrayRef<const char *> argv) {
  auto *diag_opts = new DiagnosticOptions;
  unsigned missing_arg_index, missing_arg_count;
  InputArgList args = getDriverOptTable().ParseArgs(
      argv.slice(1), missing_arg_index, missing_arg_count);
  // We ignore MissingArgCount and the return value of ParseDiagnosticArgs.
  // Any errors that would be diagnosed here will also be diagnosed later,
  // when the DiagnosticsEngine actually exists.
  (void)ParseDiagnosticArgs(*diag_opts, args);

  return diag_opts;
}

std::unique_ptr<DiagnosticsEngine> createDiagnosticsEngine(
    ArrayRef<const char *> argv, raw_ostream &log) {
  IntrusiveRefCntPtr<DiagnosticOptions> diag_opts =
      createAndPopulateDiagOpts(argv);

  TextDiagnosticPrinter *diag_client =
      new TextDiagnosticPrinter(log, &*diag_opts);

  IntrusiveRefCntPtr<DiagnosticIDs> diag_id(new DiagnosticIDs());

  auto ret = std::unique_ptr<DiagnosticsEngine>(
      new DiagnosticsEngine(diag_id, &*diag_opts, diag_client));

  return ret;
}

static int cc1InProcess(ArrayRef<const char *> argv, const char *argv0,
                        raw_ostream &log) {
  std::unique_ptr<CompilerInstance> clang(new CompilerInstance());

  clang->setVerboseOutputStream(log);

  // Initialize targets first, so that --version shows registered targets.
  llvm::InitializeAllTargets();
  llvm::InitializeAllTargetMCs();
  llvm::InitializeAllAsmPrinters();
  llvm::InitializeAllAsmParsers();

  auto diags = createDiagnosticsEngine(argv, log);
  bool success =
      CompilerInvocation::CreateFromArgs(clang->getInvocation(), argv, *diags);

  // Create the actual diagnostics engine.
  clang->createDiagnostics(diags->getClient(), false);
  if (!clang->hasDiagnostics()) return 1;

  // Set an error handler, so that any LLVM backend diagnostics go through our
  // error handler.
  llvm::install_fatal_error_handler(
      llvmErrorHandler, static_cast<void *>(&clang->getDiagnostics()));

  success = ExecuteCompilerInvocation(clang.get());

  // Our error handler depends on the Diagnostics object, which we're
  // potentially about to delete. Uninstall the handler now so that any
  // later errors use the default handling behavior instead.
  llvm::remove_fatal_error_handler();

  return !success;
}

static int cc1asInProcess(ArrayRef<const char *> argv, const char *argv0,
                          raw_ostream &log) {
  // Initialize targets and assembly printers/parsers.
  InitializeAllTargetInfos();
  InitializeAllTargetMCs();
  InitializeAllAsmParsers();

  auto diags = createDiagnosticsEngine(argv, log);
  // Set an error handler, so that any LLVM backend diagnostics go through our
  // error handler.
  ScopedFatalErrorHandler fatal_error_handler(llvmErrorHandler,
                                              static_cast<void *>(&diags));

  // Parse the arguments.
  AssemblerInvocation asm_invoke;
  if (!AssemblerInvocation::CreateFromArgs(asm_invoke, argv, *diags)) return 1;

  // Execute the invocation, unless there were parsing errors.
  bool failed = diags->hasErrorOccurred() ||
                ExecuteAssemblerInvocation(asm_invoke, *diags);

  return !!failed;
}

static int cc1Main(SmallVectorImpl<const char *> &argv) {
  // If we call the cc1 tool from the clangDriver library (through
  // Driver::CC1Main), we need to clean up the options usage count. The options
  // are currently global, and they might have been used previously by the
  // driver.
  llvm::cl::ResetAllOptionOccurrences();
  for (auto *sc : cl::getRegisteredSubcommands()) {
    for (auto &om : sc->OptionsMap) {
      cl::Option *o = om.second;
      o->setDefault();
    }
  }

  std::string log_str;
  raw_string_ostream log(log_str);

  StringRef tool = argv[1];
  int ret = 1;
  if (tool == "-cc1")
    ret = cc1InProcess(makeArrayRef(argv).slice(2), argv[0], log);
  else if (tool == "-cc1as")
    ret = cc1asInProcess(makeArrayRef(argv).slice(2), argv[0], log);
  else
    log << "error: unknown integrated tool '" << tool << "'. "
        << "Valid tools include '-cc1' and '-cc1as'.\n";

  if (ret || Environment::Get().VerboseOption()) llvm::errs() << log_str;

  return ret;
}

}  // namespace rtcu
