/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#include "comgr.h"
#include "comgr-compiler.h"
#include "comgr-device-libs.h"
#include "comgr-disassembly.h"
#include "comgr-env.h"
#include "comgr-metadata.h"
#include "comgr-objdump.h"
#include "comgr-signal.h"
#include "comgr-symbolizer.h"

#include "llvm/Demangle/Demangle.h"
#include "llvm/Object/ELFObjectFile.h"
#include "llvm/Support/TargetSelect.h"
#include <fstream>
#include <string>

#include "time-stat/ts-interface.h"

#ifndef TOPS_NOINLINE
#ifdef __GNUC__
#define TOPS_NOINLINE __attribute__((noinline))
#else
#define TOPS_NOINLINE __declspec(noinline)
#endif
#endif

using namespace llvm;
using namespace COMGR;
using namespace TimeStatistics;

static bool isLanguageValid(tops_comgr_language_t Language) {
  return Language >= TOPS_COMGR_LANGUAGE_NONE &&
         Language <= TOPS_COMGR_LANGUAGE_LAST;
}

static bool isActionValid(tops_comgr_action_kind_t ActionKind) {
  return ActionKind <= TOPS_COMGR_ACTION_LAST;
}

static bool isSymbolInfoValid(tops_comgr_symbol_info_t SymbolInfo) {
  return SymbolInfo >= TOPS_COMGR_SYMBOL_INFO_NAME_LENGTH &&
         SymbolInfo <= TOPS_COMGR_SYMBOL_INFO_LAST;
}

static tops_comgr_status_t
dispatchDisassembleAction(tops_comgr_action_kind_t ActionKind,
                          DataAction *ActionInfo, DataSet *InputSet,
                          DataSet *ResultSet, raw_ostream &LogS) {
  tops_comgr_data_set_t ResultSetT = DataSet::convert(ResultSet);

  std::string Out;
  raw_string_ostream OutS(Out);
  DisassemHelper Helper(OutS, LogS);

  TargetIdentifier Ident;
  if (auto Status = parseTargetIdentifier(ActionInfo->IsaName, Ident))
    return Status;

  // Handle the data object in set relevant to the action only
  auto Objects =
      make_filter_range(InputSet->DataObjects, [&](const DataObject *DO) {
        if (ActionKind == TOPS_COMGR_ACTION_DISASSEMBLE_RELOCATABLE_TO_SOURCE &&
            DO->DataKind == TOPS_COMGR_DATA_KIND_RELOCATABLE)
          return true;
        if (ActionKind == TOPS_COMGR_ACTION_DISASSEMBLE_EXECUTABLE_TO_SOURCE &&
            DO->DataKind == TOPS_COMGR_DATA_KIND_EXECUTABLE)
          return true;
        if (ActionKind == TOPS_COMGR_ACTION_DISASSEMBLE_BYTES_TO_SOURCE &&
            DO->DataKind == TOPS_COMGR_DATA_KIND_BYTES)
          return true;
        return false;
      });
  std::vector<std::string> Options;
  Options.emplace_back("-disassemble");
  Options.push_back((Twine("-mcpu=") + Ident.Processor).str());
  auto ActionOptions = ActionInfo->getOptions();
  Options.insert(Options.end(), ActionOptions.begin(), ActionOptions.end());
  // Loop through the input data set, perform actions and add result
  // to output data set.
  for (auto *Input : Objects) {
    if (auto Status = Helper.disassembleAction(
            StringRef(Input->Data, Input->Size), Options))
      return Status;

    tops_comgr_data_t ResultT;
    if (auto Status =
            tops_comgr_create_data(TOPS_COMGR_DATA_KIND_SOURCE, &ResultT))
      return Status;
    ScopedDataObjectReleaser ResultSDOR(ResultT);
    DataObject *Result = DataObject::convert(ResultT);
    if (auto Status = Result->setName(std::string(Input->Name) + ".s"))
      return Status;
    if (auto Status = Result->setData(OutS.str()))
      return Status;
    Out.clear();
    if (auto Status = tops_comgr_data_set_add(ResultSetT, ResultT))
      return Status;
  }

  return TOPS_COMGR_STATUS_SUCCESS;
}

static tops_comgr_status_t
dispatchCompilerAction(tops_comgr_action_kind_t ActionKind,
                       DataAction *ActionInfo, DataSet *InputSet,
                       DataSet *ResultSet, raw_ostream &LogS) {
  DTUCompiler Compiler(ActionInfo, InputSet, ResultSet, LogS);
  switch (ActionKind) {
  case TOPS_COMGR_ACTION_SOURCE_TO_PREPROCESSOR:
    return Compiler.preprocessToSource();
  case TOPS_COMGR_ACTION_COMPILE_SOURCE_TO_BC:
    return Compiler.compileToBitcode();
  case TOPS_COMGR_ACTION_LINK_BC_TO_BC:
    return Compiler.linkBitcodeToBitcode();
  case TOPS_COMGR_ACTION_CODEGEN_BC_TO_RELOCATABLE:
    return Compiler.codeGenBitcodeToRelocatable();
  case TOPS_COMGR_ACTION_CODEGEN_BC_TO_ASSEMBLY:
    return Compiler.codeGenBitcodeToAssembly();
  case TOPS_COMGR_ACTION_ASSEMBLE_SOURCE_TO_RELOCATABLE:
    return Compiler.assembleToRelocatable();
  case TOPS_COMGR_ACTION_LINK_RELOCATABLE_TO_RELOCATABLE:
    return Compiler.linkToRelocatable();
  case TOPS_COMGR_ACTION_LINK_RELOCATABLE_TO_EXECUTABLE:
    return Compiler.linkToExecutable();
  case TOPS_COMGR_ACTION_COMPILE_SOURCE_TO_FATBIN:
    return Compiler.compileToFatBin();
  case TOPS_COMGR_ACTION_COMPILE_SOURCE_WITH_DEVICE_LIBS_TO_BC:
    return Compiler.compileToBitcode(true);

  default:
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
  }
}

static tops_comgr_status_t dispatchAddAction(tops_comgr_action_kind_t ActionKind,
                                            DataAction *ActionInfo,
                                            DataSet *InputSet,
                                            DataSet *ResultSet) {
  for (DataObject *Data : InputSet->DataObjects) {
    Data->RefCount++;
    ResultSet->DataObjects.insert(Data);
  }
  switch (ActionKind) {
  case TOPS_COMGR_ACTION_ADD_PRECOMPILED_HEADERS:
    return addPrecompiledHeaders(ActionInfo, ResultSet);
  case TOPS_COMGR_ACTION_ADD_DEVICE_LIBRARIES:
    return addDeviceLibraries(ActionInfo, ResultSet);
  default:
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
  }
}

StringRef getActionKindName(tops_comgr_action_kind_t ActionKind) {
  switch (ActionKind) {
  case TOPS_COMGR_ACTION_SOURCE_TO_PREPROCESSOR:
    return "TOPS_COMGR_ACTION_SOURCE_TO_PREPROCESSOR";
  case TOPS_COMGR_ACTION_ADD_PRECOMPILED_HEADERS:
    return "TOPS_COMGR_ACTION_ADD_PRECOMPILED_HEADERS";
  case TOPS_COMGR_ACTION_COMPILE_SOURCE_TO_BC:
    return "TOPS_COMGR_ACTION_COMPILE_SOURCE_TO_BC";
  case TOPS_COMGR_ACTION_ADD_DEVICE_LIBRARIES:
    return "TOPS_COMGR_ACTION_ADD_DEVICE_LIBRARIES";
  case TOPS_COMGR_ACTION_LINK_BC_TO_BC:
    return "TOPS_COMGR_ACTION_LINK_BC_TO_BC";
  case TOPS_COMGR_ACTION_OPTIMIZE_BC_TO_BC:
    return "TOPS_COMGR_ACTION_OPTIMIZE_BC_TO_BC";
  case TOPS_COMGR_ACTION_CODEGEN_BC_TO_RELOCATABLE:
    return "TOPS_COMGR_ACTION_CODEGEN_BC_TO_RELOCATABLE";
  case TOPS_COMGR_ACTION_CODEGEN_BC_TO_ASSEMBLY:
    return "TOPS_COMGR_ACTION_CODEGEN_BC_TO_ASSEMBLY";
  case TOPS_COMGR_ACTION_LINK_RELOCATABLE_TO_RELOCATABLE:
    return "TOPS_COMGR_ACTION_LINK_RELOCATABLE_TO_RELOCATABLE";
  case TOPS_COMGR_ACTION_LINK_RELOCATABLE_TO_EXECUTABLE:
    return "TOPS_COMGR_ACTION_LINK_RELOCATABLE_TO_EXECUTABLE";
  case TOPS_COMGR_ACTION_ASSEMBLE_SOURCE_TO_RELOCATABLE:
    return "TOPS_COMGR_ACTION_ASSEMBLE_SOURCE_TO_RELOCATABLE";
  case TOPS_COMGR_ACTION_DISASSEMBLE_RELOCATABLE_TO_SOURCE:
    return "TOPS_COMGR_ACTION_DISASSEMBLE_RELOCATABLE_TO_SOURCE";
  case TOPS_COMGR_ACTION_DISASSEMBLE_EXECUTABLE_TO_SOURCE:
    return "TOPS_COMGR_ACTION_DISASSEMBLE_EXECUTABLE_TO_SOURCE";
  case TOPS_COMGR_ACTION_DISASSEMBLE_BYTES_TO_SOURCE:
    return "TOPS_COMGR_ACTION_DISASSEMBLE_BYTES_TO_SOURCE";
  case TOPS_COMGR_ACTION_COMPILE_SOURCE_TO_FATBIN:
    return "TOPS_COMGR_ACTION_COMPILE_SOURCE_TO_FATBIN";
  case TOPS_COMGR_ACTION_COMPILE_SOURCE_WITH_DEVICE_LIBS_TO_BC:
    return "TOPS_COMGR_ACTION_COMPILE_SOURCE_WITH_DEVICE_LIBS_TO_BC";
  default:
    return "UNKNOWN_ACTION_KIND";
  }
}

static StringRef getLanguageName(tops_comgr_language_t Language) {
  switch (Language) {
  case TOPS_COMGR_LANGUAGE_NONE:
    return "TOPS_COMGR_LANGUAGE_NONE";
  case TOPS_COMGR_LANGUAGE_OPENCL_1_2:
    return "TOPS_COMGR_LANGUAGE_OPENCL_1_2";
  case TOPS_COMGR_LANGUAGE_OPENCL_2_0:
    return "TOPS_COMGR_LANGUAGE_OPENCL_2_0";
  case TOPS_COMGR_LANGUAGE_HC:
    return "TOPS_COMGR_LANGUAGE_HC";
  case TOPS_COMGR_LANGUAGE_TOPS:
    return "TOPS_COMGR_LANGUAGE_TOPS";
  }

  llvm_unreachable("invalid language");
}

static StringRef getStatusName(tops_comgr_status_t Status) {
  switch (Status) {
  case TOPS_COMGR_STATUS_SUCCESS:
    return "TOPS_COMGR_STATUS_SUCCESS";
  case TOPS_COMGR_STATUS_ERROR:
    return "TOPS_COMGR_STATUS_ERROR";
  case TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT:
    return "TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT";
  case TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES:
    return "TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES";
  }

  llvm_unreachable("invalid status");
}

/// Perform a simple quoting of an option to allow separating options with
/// space in debug output. The option is surrounded by double quotes, and
/// any embedded double quotes or backslashes are preceeded by a backslash.
static void printQuotedOption(raw_ostream &OS, StringRef Option) {
  OS << '"';
  for (const char C : Option) {
    if (C == '"' || C == '\\')
      OS << '\\';
    OS << C;
  }
  OS << '"';
}

bool COMGR::isDataKindValid(tops_comgr_data_kind_t DataKind) {
  return DataKind > TOPS_COMGR_DATA_KIND_UNDEF &&
         DataKind <= TOPS_COMGR_DATA_KIND_LAST;
}

tops_comgr_status_t COMGR::setCStr(char *&Dest, StringRef Src, size_t *Size) {
  free(Dest);
  Dest = reinterpret_cast<char *>(malloc(Src.size() + 1));
  if (!Dest)
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;
  memcpy(Dest, Src.data(), Src.size());
  Dest[Src.size()] = '\0';
  if (Size)
    *Size = Src.size();
  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t COMGR::parseTargetIdentifier(StringRef IdentStr,
                                                TargetIdentifier &Ident) {
  SmallVector<StringRef, 5> IsaNameComponents;
  IdentStr.split(IsaNameComponents, '-', 4);
  if (IsaNameComponents.size() != 5)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  Ident.Arch = IsaNameComponents[0];
  Ident.Vendor = IsaNameComponents[1];
  Ident.OS = IsaNameComponents[2];
  Ident.Environ = IsaNameComponents[3];

  Ident.Features.clear();
  IsaNameComponents[4].split(Ident.Features, ':');

  Ident.Processor = Ident.Features[0];
  Ident.Features.erase(Ident.Features.begin());

  size_t IsaIndex;

  tops_comgr_status_t Status = metadata::getIsaIndex(IdentStr, IsaIndex);
  if (Status != TOPS_COMGR_STATUS_SUCCESS)
    return Status;

  for (auto Feature : Ident.Features) {
    if (!metadata::isSupportedFeature(IsaIndex, Feature))
      return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
  }

  return TOPS_COMGR_STATUS_SUCCESS;
}

void COMGR::ensureLLVMInitialized() {
  static bool LLVMInitialized = false;
  if (LLVMInitialized)
    return;
  LLVMInitializeDTUTarget();
  LLVMInitializeDTUTargetInfo();
  LLVMInitializeDTUTargetMC();
  LLVMInitializeDTUDisassembler();
  LLVMInitializeGCUDisassembler();
  LLVMInitializeDTUAsmParser();
  LLVMInitializeDTUAsmPrinter();
  LLVMInitialized = true;
}

void COMGR::clearLLVMOptions() {
  cl::ResetAllOptionOccurrences();
  for (auto *SC : cl::getRegisteredSubcommands()) {
    for (auto &OM : SC->OptionsMap) {
      cl::Option *O = OM.second;
      O->setDefault();
    }
  }
}

DataObject::DataObject(tops_comgr_data_kind_t DataKind)
    : DataKind(DataKind), Data(nullptr), Name(nullptr), Size(0), RefCount(1),
      DataSym(nullptr) {}

DataObject::~DataObject() {
  DataKind = TOPS_COMGR_DATA_KIND_UNDEF;
  clearData();
  free(Name);
  delete DataSym;
}

DataObject *DataObject::allocate(tops_comgr_data_kind_t DataKind) {
  return new (std::nothrow) DataObject(DataKind);
}

void DataObject::release() {
  if (--RefCount == 0)
    delete this;
}

tops_comgr_status_t DataObject::setName(llvm::StringRef Name) {
  return setCStr(this->Name, Name);
}

tops_comgr_status_t DataObject::setData(llvm::StringRef Data) {
  clearData();
  return setCStr(this->Data, Data, &Size);
}

tops_comgr_status_t DataObject::setData(std::unique_ptr<llvm::MemoryBuffer> MB) {
  Buffer = std::move(MB);
  Data = const_cast<char *>(Buffer->getBufferStart());
  Size = Buffer->getBufferSize();
  return TOPS_COMGR_STATUS_SUCCESS;
}

void DataObject::clearData() {
  if (Buffer) {
    Buffer.reset();
  } else {
    free(Data);
  }

  Data = nullptr;
  Size = 0;
}

DataSet::DataSet() : DataObjects() {}
DataSet::~DataSet() {
  for (DataObject *Data : DataObjects)
    Data->release();
}

DataAction::DataAction()
    : IsaName(nullptr), Path(nullptr), Language(TOPS_COMGR_LANGUAGE_NONE),
      Logging(false), AreOptionsList(false) {}

DataAction::~DataAction() {
  free(IsaName);
  free(Path);
}

tops_comgr_status_t DataAction::setIsaName(llvm::StringRef IsaName) {
  return setCStr(this->IsaName, IsaName);
}

tops_comgr_status_t DataAction::setActionPath(llvm::StringRef ActionPath) {
  return setCStr(this->Path, ActionPath);
}

tops_comgr_status_t DataAction::setOptionsFlat(StringRef Options) {
  AreOptionsList = false;
  FlatOptions = Options.str();
  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t DataAction::getOptionsFlat(StringRef &Options) {
  if (AreOptionsList)
    return TOPS_COMGR_STATUS_ERROR;
  Options = StringRef(FlatOptions.c_str(), FlatOptions.size() + 1);
  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t DataAction::setOptionList(ArrayRef<const char *> Options) {
  AreOptionsList = true;
  ListOptions.clear();
  for (auto &Option : Options)
    ListOptions.push_back(Option);
  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t DataAction::getOptionListCount(size_t &Size) {
  if (!AreOptionsList)
    return TOPS_COMGR_STATUS_ERROR;
  Size = ListOptions.size();
  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t DataAction::getOptionListItem(size_t Index,
                                                 StringRef &Option) {
  if (!AreOptionsList)
    return TOPS_COMGR_STATUS_ERROR;
  if (Index >= ListOptions.size())
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
  auto &Str = ListOptions[Index];
  Option = StringRef(Str.c_str(), Str.size() + 1);
  return TOPS_COMGR_STATUS_SUCCESS;
}

ArrayRef<std::string> DataAction::getOptions(bool IsDeviceLibs) {
  // In the legacy path the ListOptions is used as a buffer to split the
  // options in. We have to do this lazily as the delimiter depends on
  // IsDeviceLibs. We could avoid re-splitting in the case where the same call
  // is repeated, but this path will be deprecated and removed anyway.
  if (!AreOptionsList) {
    ListOptions.clear();
    StringRef OptionsRef(FlatOptions);
    SmallVector<StringRef, 16> OptionRefs;
    if (IsDeviceLibs)
      OptionsRef.split(OptionRefs, ',', -1, false);
    else
      OptionsRef.split(OptionRefs, ' ');
    for (auto &Option : OptionRefs)
      ListOptions.push_back(std::string(Option));
  }

  return ListOptions;
}

tops_comgr_metadata_kind_t DataMeta::getMetadataKind() {
  if (DocNode.isScalar())
    return TOPS_COMGR_METADATA_KIND_STRING;
  if (DocNode.isArray())
    return TOPS_COMGR_METADATA_KIND_LIST;
  if (DocNode.isMap())
    return TOPS_COMGR_METADATA_KIND_MAP;
  // treat as NULL
  return TOPS_COMGR_METADATA_KIND_NULL;
}

std::string DataMeta::convertDocNodeToString(msgpack::DocNode DocNode) {
  assert(DocNode.isScalar() && "cannot convert non-scalar DocNode to string");
  if (MetaDoc->EmitIntegerBooleans &&
      DocNode.getKind() == msgpack::Type::Boolean)
    return DocNode.getBool() ? "1" : "0";
  return DocNode.toString();
}

DataSymbol::DataSymbol(SymbolContext *DataSym) : DataSym(DataSym) {}
DataSymbol::~DataSymbol() { delete DataSym; }

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_status_string
    //
    (tops_comgr_status_t Status, const char **StatusString) {
  if (!StatusString || Status < TOPS_COMGR_STATUS_SUCCESS ||
      Status > TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  switch (Status) {
  case TOPS_COMGR_STATUS_SUCCESS:
    *StatusString = "SUCCESS";
    break;
  case TOPS_COMGR_STATUS_ERROR:
    *StatusString = "ERROR";
    break;
  case TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT:
    *StatusString = "INVALID_ARGUMENT";
    break;
  case TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES:
    *StatusString = "OUT_OF_RESOURCES";
    break;
  }

  return TOPS_COMGR_STATUS_SUCCESS;
}

void
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_get_version
    //
    (size_t *Major, size_t *Minor) {
  *Major = TOPS_COMGR_INTERFACE_VERSION_MAJOR;
  *Minor = TOPS_COMGR_INTERFACE_VERSION_MINOR;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_get_isa_count
    //
    (size_t *Count) {
  if (!Count)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  *Count = metadata::getIsaCount();

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_get_isa_name
    //
    (size_t Index, const char **IsaName) {
  if (!IsaName || Index >= metadata::getIsaCount())
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  *IsaName = metadata::getIsaName(Index);

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_get_isa_metadata
    //
    (const char *IsaName, tops_comgr_metadata_node_t *MetadataNode) {
  if (!IsaName || !MetadataNode)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  std::unique_ptr<DataMeta> MetaP(new (std::nothrow) DataMeta());
  if (!MetaP)
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;

  std::unique_ptr<MetaDocument> MetaDoc(new (std::nothrow) MetaDocument());
  if (!MetaDoc)
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;

  if (auto Status = metadata::getIsaMetadata(IsaName, MetaDoc->Document))
    return Status;

  MetaP->MetaDoc.reset(MetaDoc.release());
  MetaP->MetaDoc->EmitIntegerBooleans = true;
  MetaP->DocNode = MetaP->MetaDoc->Document.getRoot();

  *MetadataNode = DataMeta::convert(MetaP.release());

  return TOPS_COMGR_STATUS_SUCCESS;
}

// API functions on Data Object

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_create_data
    //
    (tops_comgr_data_kind_t DataKind, tops_comgr_data_t *Data) {
  if (!Data || DataKind <= TOPS_COMGR_DATA_KIND_UNDEF ||
      DataKind > TOPS_COMGR_DATA_KIND_LAST)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  DataObject *DataP = DataObject::allocate(DataKind);
  if (!DataP)
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;

  *Data = DataObject::convert(DataP);

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_release_data
    //
    (tops_comgr_data_t Data) {
  DataObject *DataP = DataObject::convert(Data);

  if (!DataP || !DataP->hasValidDataKind())
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  DataP->release();

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_get_data_kind
    //
    (tops_comgr_data_t Data, tops_comgr_data_kind_t *DataKind) {
  DataObject *DataP = DataObject::convert(Data);

  if (!DataP || !DataP->hasValidDataKind() || !DataKind) {
    *DataKind = TOPS_COMGR_DATA_KIND_UNDEF;
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
  }

  *DataKind = DataP->DataKind;

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_set_data
    //
    (tops_comgr_data_t Data, size_t Size, const char *Bytes) {
  DataObject *DataP = DataObject::convert(Data);

  if (!DataP || !DataP->hasValidDataKind() || !Size || !Bytes)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  return DataP->setData(StringRef(Bytes, Size));
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_get_data
    //
    (tops_comgr_data_t Data, size_t *Size, char *Bytes) {
  DataObject *DataP = DataObject::convert(Data);

  if (!DataP || !DataP->Data || !DataP->hasValidDataKind() || !Size)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  if (Bytes)
    memcpy(Bytes, DataP->Data, *Size);
  else
    *Size = DataP->Size;

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_set_data_name
    //
    (tops_comgr_data_t Data, const char *Name) {
  DataObject *DataP = DataObject::convert(Data);

  if (!DataP || !DataP->hasValidDataKind())
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  return DataP->setName(Name);
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_get_data_name
    //
    (tops_comgr_data_t Data, size_t *Size, char *Name) {
  DataObject *DataP = DataObject::convert(Data);

  if (!DataP || !DataP->hasValidDataKind() || !Size)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  if (Name)
    memcpy(Name, DataP->Name, *Size);
  else
    *Size = strlen(DataP->Name) + 1; // include terminating null

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_create_symbolizer_info
    //
    (tops_comgr_data_t CodeObject,
     void (*PrintSymbolCallback)(const char *, void *),
     tops_comgr_symbolizer_info_t *SymbolizerInfo) {

  DataObject *CodeObjectP = DataObject::convert(CodeObject);
  if (!CodeObjectP || !PrintSymbolCallback ||
      !(CodeObjectP->DataKind == TOPS_COMGR_DATA_KIND_RELOCATABLE ||
        CodeObjectP->DataKind == TOPS_COMGR_DATA_KIND_EXECUTABLE ||
        CodeObjectP->DataKind == TOPS_COMGR_DATA_KIND_BYTES))
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  ensureLLVMInitialized();

  return Symbolizer::create(CodeObjectP, PrintSymbolCallback, SymbolizerInfo);
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_destroy_symbolizer_info
    //
    (tops_comgr_symbolizer_info_t SymbolizerInfo) {

  Symbolizer *SI = Symbolizer::convert(SymbolizerInfo);
  if (!SI) {
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
  }

  delete SI;
  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_symbolize
    //
    (tops_comgr_symbolizer_info_t SymbolizeInfo, uint64_t Address, bool IsCode,
     void *UserData) {

  Symbolizer *SI = Symbolizer::convert(SymbolizeInfo);
  if (!SI || !UserData) {
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
  }

  return SI->symbolize(Address, IsCode, UserData);
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_get_data_isa_name
    //
    (tops_comgr_data_t Data, size_t *Size, char *IsaName) {
  DataObject *DataP = DataObject::convert(Data);

  if (!DataP || !Size ||
      (DataP->DataKind != TOPS_COMGR_DATA_KIND_RELOCATABLE &&
       DataP->DataKind != TOPS_COMGR_DATA_KIND_EXECUTABLE))
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  std::string ElfIsaName;
  tops_comgr_status_t Status = metadata::getElfIsaName(DataP, ElfIsaName);

  if (Status == TOPS_COMGR_STATUS_SUCCESS) {
    if (IsaName) {
      memcpy(IsaName, ElfIsaName.c_str(),
             std::min(*Size, ElfIsaName.size() + 1));
    }

    *Size = ElfIsaName.size() + 1;
  }

  return Status;
}

// API functions on Data Set

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_create_data_set
    //
    (tops_comgr_data_set_t *Set) {
  if (!Set)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  DataSet *SetP = new (std::nothrow) DataSet();
  if (!SetP)
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;

  *Set = DataSet::convert(SetP);

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_destroy_data_set
    //
    (tops_comgr_data_set_t Set) {
  DataSet *SetP = DataSet::convert(Set);

  if (!SetP)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  delete SetP;

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_data_set_add
    //
    (tops_comgr_data_set_t Set, tops_comgr_data_t Data) {
  DataSet *SetP = DataSet::convert(Set);
  DataObject *DataP = DataObject::convert(Data);

  if (!SetP || !DataP || !DataP->hasValidDataKind() || !DataP->Name)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  // SmallSetVector: will not add if data was already added
  if (SetP->DataObjects.insert(DataP))
    DataP->RefCount++;

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_data_set_remove
    //
    (tops_comgr_data_set_t Set, tops_comgr_data_kind_t DataKind) {
  DataSet *SetP = DataSet::convert(Set);

  if (!SetP || !isDataKindValid(DataKind))
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  SmallVector<DataObject *, 8> Tmp = SetP->DataObjects.takeVector();

  for (DataObject *Data : Tmp) {
    if (Data->DataKind == DataKind)
      Data->release();
    else
      SetP->DataObjects.insert(Data);
  }

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_data_count
    //
    (tops_comgr_data_set_t Set, tops_comgr_data_kind_t DataKind, size_t *Count) {
  DataSet *SetP = DataSet::convert(Set);

  if (!SetP || !isDataKindValid(DataKind) || !Count)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  *Count = 0;
  for (DataObject *Data : SetP->DataObjects)
    if (Data->DataKind == DataKind)
      *Count += 1;

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_data_get_data
    //
    (tops_comgr_data_set_t Set, tops_comgr_data_kind_t DataKind, size_t Index,
     tops_comgr_data_t *Data) {
  DataSet *SetP = DataSet::convert(Set);

  if (!SetP || !isDataKindValid(DataKind) || !Data)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  size_t N;
  if (auto Status = tops_comgr_action_data_count(Set, DataKind, &N))
    return Status;
  if (Index > N)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  N = 0;
  for (auto &I : SetP->DataObjects) {
    if (I->DataKind == DataKind) {
      if (N++ == Index) {
        I->RefCount++;
        *Data = DataObject::convert(I);
        return TOPS_COMGR_STATUS_SUCCESS;
      }
    }
  }

  return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_create_action_info
    //
    (tops_comgr_action_info_t *ActionInfo) {
  if (!ActionInfo)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  DataAction *ActionP = new (std::nothrow) DataAction();
  if (!ActionP)
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;

  *ActionInfo = DataAction::convert(ActionP);

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_destroy_action_info
    //
    (tops_comgr_action_info_t ActionInfo) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  delete ActionP;

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_info_set_isa_name
    //
    (tops_comgr_action_info_t ActionInfo, const char *IsaName) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  if (!IsaName || StringRef(IsaName) == "") {
    free(ActionP->IsaName);
    ActionP->IsaName = nullptr;
    return TOPS_COMGR_STATUS_SUCCESS;
  }

  if (!metadata::isValidIsaName(IsaName))
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  return ActionP->setIsaName(IsaName);
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_info_get_isa_name
    //
    (tops_comgr_action_info_t ActionInfo, size_t *Size, char *IsaName) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP || !Size)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  if (IsaName)
    memcpy(IsaName, ActionP->IsaName, *Size);
  else
    *Size = strlen(ActionP->IsaName) + 1; // include terminating null

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_info_set_language
    //
    (tops_comgr_action_info_t ActionInfo, tops_comgr_language_t Language) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP || !isLanguageValid(Language))
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  ActionP->Language = Language;

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_info_get_language
    //
    (tops_comgr_action_info_t ActionInfo, tops_comgr_language_t *Language) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP || !Language)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  *Language = ActionP->Language;

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_info_set_options
    //
    (tops_comgr_action_info_t ActionInfo, const char *Options) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  return ActionP->setOptionsFlat(Options);
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_info_get_options
    //
    (tops_comgr_action_info_t ActionInfo, size_t *Size, char *Options) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP || !Size)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  StringRef ActionOptions;
  if (auto Status = ActionP->getOptionsFlat(ActionOptions))
    return Status;

  if (Options)
    memcpy(Options, ActionOptions.data(), *Size);
  else
    *Size = ActionOptions.size();

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_info_set_option_list
    //
    (tops_comgr_action_info_t ActionInfo, const char *Options[], size_t Count) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP || (!Options && Count))
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  return ActionP->setOptionList(ArrayRef<const char *>(Options, Count));
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_info_get_option_list_count
    //
    (tops_comgr_action_info_t ActionInfo, size_t *Count) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP || !Count)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  return ActionP->getOptionListCount(*Count);
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_info_get_option_list_item
    //
    (tops_comgr_action_info_t ActionInfo, size_t Index, size_t *Size,
     char *Option) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP || !Size)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  StringRef ActionOption;
  if (auto Status = ActionP->getOptionListItem(Index, ActionOption))
    return Status;

  if (Option)
    memcpy(Option, ActionOption.data(), *Size);
  else
    *Size = ActionOption.size();

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_info_set_working_directory_path
    //
    (tops_comgr_action_info_t ActionInfo, const char *Path) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  ActionP->setActionPath(Path);

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_info_get_working_directory_path
    //
    (tops_comgr_action_info_t ActionInfo, size_t *Size, char *Path) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP || !Size)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  if (Path)
    memcpy(Path, ActionP->Path, *Size);
  else
    *Size = strlen(ActionP->Path) + 1; // include terminating 0

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_info_set_logging
    //
    (tops_comgr_action_info_t ActionInfo, bool Logging) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  ActionP->Logging = Logging;

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_action_info_get_logging
    //
    (tops_comgr_action_info_t ActionInfo, bool *Logging) {
  DataAction *ActionP = DataAction::convert(ActionInfo);

  if (!ActionP)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  *Logging = ActionP->Logging;

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_do_action
    //
    (tops_comgr_action_kind_t ActionKind, tops_comgr_action_info_t ActionInfo,
     tops_comgr_data_set_t InputSet, tops_comgr_data_set_t ResultSet) {
  DataAction *ActionInfoP = DataAction::convert(ActionInfo);
  DataSet *InputSetP = DataSet::convert(InputSet);
  DataSet *ResultSetP = DataSet::convert(ResultSet);

  if (!isActionValid(ActionKind) || !InputSetP || !ResultSetP)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  ensureLLVMInitialized();

  // Save signal handlers so that they can be restored after the action has
  // completed.
  if (auto Status = signal::saveHandlers())
    return Status;

  // The normal log stream, used to return via a TOPS_COMGR_DATA_KIND_LOG object.
  std::string LogStr;
  std::string PerfLog = "PerfStatsLog.txt";
  raw_string_ostream LogS(LogStr);

  // The log stream when redirecting to a file.
  std::unique_ptr<raw_fd_ostream> LogF;

  // Pointer to the currently selected log stream.
  raw_ostream *LogP = &LogS;

  if (Optional<StringRef> RedirectLogs = env::getRedirectLogs()) {
    StringRef RedirectLog = *RedirectLogs;
    if (RedirectLog == "stdout")
      LogP = &outs();
    else if (RedirectLog == "stderr")
      LogP = &errs();
    else {
      std::error_code EC;
      LogF.reset(new (std::nothrow) raw_fd_ostream(
          RedirectLog, EC, sys::fs::OF_Text | sys::fs::OF_Append));
      if (EC) {
        LogF.reset();
        *LogP << "Comgr unable to redirect log to file '" << RedirectLog
              << "': " << EC.message() << "\n";
      } else {
        LogP = LogF.get();
        PerfLog = RedirectLog.str();
      }
    }
  }

  InitTimeStatistics(PerfLog);

  if (env::shouldEmitVerboseLogs()) {
    *LogP << "tops_comgr_do_action:\n"
          << "\t  ActionKind: " << getActionKindName(ActionKind) << '\n'
          << "\t     IsaName: " << ActionInfoP->IsaName << '\n'
          << "\t     Options:";
    for (auto &Option : ActionInfoP->getOptions(
             ActionKind == TOPS_COMGR_ACTION_ADD_DEVICE_LIBRARIES)) {
      *LogP << ' ';
      printQuotedOption(*LogP, Option);
    }
    *LogP << '\n'
          << "\t        Path: " << ActionInfoP->Path << '\n'
          << "\t    Language: " << getLanguageName(ActionInfoP->Language)
          << '\n';
  }

  tops_comgr_status_t ActionStatus;

  ProfilePoint ProfileAction(getActionKindName(ActionKind));
  switch (ActionKind) {
  case TOPS_COMGR_ACTION_DISASSEMBLE_RELOCATABLE_TO_SOURCE:
  case TOPS_COMGR_ACTION_DISASSEMBLE_EXECUTABLE_TO_SOURCE:
  case TOPS_COMGR_ACTION_DISASSEMBLE_BYTES_TO_SOURCE:
    ActionStatus = dispatchDisassembleAction(ActionKind, ActionInfoP, InputSetP,
                                             ResultSetP, *LogP);
    break;
  case TOPS_COMGR_ACTION_SOURCE_TO_PREPROCESSOR:
  case TOPS_COMGR_ACTION_COMPILE_SOURCE_TO_BC:
  case TOPS_COMGR_ACTION_LINK_BC_TO_BC:
  case TOPS_COMGR_ACTION_CODEGEN_BC_TO_RELOCATABLE:
  case TOPS_COMGR_ACTION_CODEGEN_BC_TO_ASSEMBLY:
  case TOPS_COMGR_ACTION_ASSEMBLE_SOURCE_TO_RELOCATABLE:
  case TOPS_COMGR_ACTION_LINK_RELOCATABLE_TO_RELOCATABLE:
  case TOPS_COMGR_ACTION_LINK_RELOCATABLE_TO_EXECUTABLE:
  case TOPS_COMGR_ACTION_COMPILE_SOURCE_TO_FATBIN:
  case TOPS_COMGR_ACTION_COMPILE_SOURCE_WITH_DEVICE_LIBS_TO_BC:
    ActionStatus = dispatchCompilerAction(ActionKind, ActionInfoP, InputSetP,
                                          ResultSetP, *LogP);
    break;
  case TOPS_COMGR_ACTION_ADD_PRECOMPILED_HEADERS:
  case TOPS_COMGR_ACTION_ADD_DEVICE_LIBRARIES:
    ActionStatus =
        dispatchAddAction(ActionKind, ActionInfoP, InputSetP, ResultSetP);
    break;
  default:
    ActionStatus = TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
  }
  ProfileAction.finish();

  // Restore signal handlers.
  if (auto Status = signal::restoreHandlers())
    return Status;

  if (env::shouldEmitVerboseLogs())
    *LogP << "\tReturnStatus: " << getStatusName(ActionStatus) << "\n\n";

  if (ActionInfoP->Logging) {
    tops_comgr_data_t LogT;
    if (auto Status = tops_comgr_create_data(TOPS_COMGR_DATA_KIND_LOG, &LogT))
      return Status;
    ScopedDataObjectReleaser LogSDOR(LogT);
    DataObject *Log = DataObject::convert(LogT);
    if (auto Status = Log->setName("comgr.log"))
      return Status;
    if (auto Status = Log->setData(LogS.str()))
      return Status;
    if (auto Status = tops_comgr_data_set_add(ResultSet, LogT))
      return Status;
  }

  return ActionStatus;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_get_data_metadata
    //
    (tops_comgr_data_t Data, tops_comgr_metadata_node_t *MetadataNode) {
  DataObject *DataP = DataObject::convert(Data);

  if (!DataP || !DataP->hasValidDataKind() ||
      DataP->DataKind == TOPS_COMGR_DATA_KIND_UNDEF || !MetadataNode)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  std::unique_ptr<DataMeta> MetaP(new (std::nothrow) DataMeta());
  if (!MetaP)
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;

  MetaDocument *MetaDoc = new (std::nothrow) MetaDocument();
  if (!MetaDoc)
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;

  MetaP->MetaDoc.reset(MetaDoc);
  MetaP->DocNode = MetaP->MetaDoc->Document.getRoot();

  if (auto Status = metadata::getMetadataRoot(DataP, MetaP.get()))
    return Status;

  // if no metadata found in this data object, still return SUCCESS but
  // with default NULL kind

  *MetadataNode = DataMeta::convert(MetaP.release());

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_destroy_metadata
    //
    (tops_comgr_metadata_node_t MetadataNode) {
  DataMeta *MetaP = DataMeta::convert(MetadataNode);
  delete MetaP;
  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_get_metadata_kind
    //
    (tops_comgr_metadata_node_t MetadataNode,
     tops_comgr_metadata_kind_t *MetadataKind) {
  DataMeta *MetaP = DataMeta::convert(MetadataNode);

  if (!MetadataKind)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  *MetadataKind = MetaP->getMetadataKind();

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_get_metadata_string
    //
    (tops_comgr_metadata_node_t MetadataNode, size_t *Size, char *String) {
  DataMeta *MetaP = DataMeta::convert(MetadataNode);

  if (MetaP->getMetadataKind() != TOPS_COMGR_METADATA_KIND_STRING || !Size)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  std::string Str = MetaP->convertDocNodeToString(MetaP->DocNode);

  if (String)
    memcpy(String, Str.c_str(), *Size);
  else
    *Size = Str.size() + 1;

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_get_metadata_map_size
    //
    (tops_comgr_metadata_node_t MetadataNode, size_t *Size) {
  DataMeta *MetaP = DataMeta::convert(MetadataNode);

  if (MetaP->getMetadataKind() != TOPS_COMGR_METADATA_KIND_MAP || !Size)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  *Size = MetaP->DocNode.getMap().size();

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_iterate_map_metadata
    //
    (tops_comgr_metadata_node_t MetadataNode,
     tops_comgr_status_t (*Callback)(tops_comgr_metadata_node_t,
                                    tops_comgr_metadata_node_t, void *),
     void *UserData) {
  DataMeta *MetaP = DataMeta::convert(MetadataNode);

  if (MetaP->getMetadataKind() != TOPS_COMGR_METADATA_KIND_MAP || !Callback)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  auto Map = MetaP->DocNode.getMap();

  for (auto &KV : Map) {
    if (KV.first.isEmpty() || KV.second.isEmpty())
      return TOPS_COMGR_STATUS_ERROR;
    std::unique_ptr<DataMeta> KeyP(new (std::nothrow) DataMeta());
    std::unique_ptr<DataMeta> ValueP(new (std::nothrow) DataMeta());
    if (!KeyP || !ValueP)
      return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;
    KeyP->MetaDoc = MetaP->MetaDoc;
    KeyP->DocNode = KV.first;
    ValueP->MetaDoc = MetaP->MetaDoc;
    ValueP->DocNode = KV.second;
    (*Callback)(DataMeta::convert(KeyP.get()), DataMeta::convert(ValueP.get()),
                UserData);
  }

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_metadata_lookup
    //
    (tops_comgr_metadata_node_t MetadataNode, const char *Key,
     tops_comgr_metadata_node_t *Value) {
  DataMeta *MetaP = DataMeta::convert(MetadataNode);

  if (MetaP->getMetadataKind() != TOPS_COMGR_METADATA_KIND_MAP || !Key || !Value)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  for (auto Iter : MetaP->DocNode.getMap()) {
    if (!Iter.first.isScalar() ||
        StringRef(Key) != MetaP->convertDocNodeToString(Iter.first))
      continue;

    DataMeta *NewMetaP = new (std::nothrow) DataMeta();
    if (!NewMetaP)
      return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;

    NewMetaP->MetaDoc = MetaP->MetaDoc;
    NewMetaP->DocNode = Iter.second;
    *Value = DataMeta::convert(NewMetaP);

    return TOPS_COMGR_STATUS_SUCCESS;
  }

  return TOPS_COMGR_STATUS_ERROR;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_get_metadata_list_size
    //
    (tops_comgr_metadata_node_t MetadataNode, size_t *Size) {
  DataMeta *MetaP = DataMeta::convert(MetadataNode);

  if (MetaP->getMetadataKind() != TOPS_COMGR_METADATA_KIND_LIST || !Size)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  *Size = MetaP->DocNode.getArray().size();

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_index_list_metadata
    //
    (tops_comgr_metadata_node_t MetadataNode, size_t Index,
     tops_comgr_metadata_node_t *Value) {
  DataMeta *MetaP = DataMeta::convert(MetadataNode);

  if (MetaP->getMetadataKind() != TOPS_COMGR_METADATA_KIND_LIST || !Value)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  auto List = MetaP->DocNode.getArray();

  if (Index >= List.size())
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  DataMeta *NewMetaP = new (std::nothrow) DataMeta();
  if (!NewMetaP)
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;

  NewMetaP->MetaDoc = MetaP->MetaDoc;
  NewMetaP->DocNode = List[Index];
  *Value = DataMeta::convert(NewMetaP);

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_iterate_symbols
    //
    (tops_comgr_data_t Data,
     tops_comgr_status_t (*Callback)(tops_comgr_symbol_t, void *),
     void *UserData) {
  SymbolHelper Helper;
  DataObject *DataP = DataObject::convert(Data);

  if (!DataP || !DataP->hasValidDataKind() ||
      !(DataP->DataKind == TOPS_COMGR_DATA_KIND_RELOCATABLE ||
        DataP->DataKind == TOPS_COMGR_DATA_KIND_EXECUTABLE) ||
      !Callback)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  ensureLLVMInitialized();

  StringRef Ins(DataP->Data, DataP->Size);
  return Helper.iterateTable(Ins, DataP->DataKind, Callback, UserData);
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_symbol_lookup
    //
    (tops_comgr_data_t Data, const char *Name, tops_comgr_symbol_t *Symbol) {
  DataObject *DataP = DataObject::convert(Data);
  SymbolHelper Helper;

  if (!DataP || !DataP->hasValidDataKind() ||
      !(DataP->DataKind == TOPS_COMGR_DATA_KIND_RELOCATABLE ||
        DataP->DataKind == TOPS_COMGR_DATA_KIND_EXECUTABLE))
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  ensureLLVMInitialized();

  // look through the symbol table for a symbol name based
  // on the data object.

  StringRef Ins(DataP->Data, DataP->Size);
  SymbolContext *Sym = Helper.createBinary(Ins, Name, DataP->DataKind);
  if (!Sym)
    return TOPS_COMGR_STATUS_ERROR;

  DataSymbol *SymP = new (std::nothrow) DataSymbol(Sym);
  if (!SymP)
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;

  *Symbol = DataSymbol::convert(SymP);

  // Update the symbol field in the data object
  delete DataP->DataSym;
  DataP->DataSym = SymP;

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_symbol_get_info
    //
    (tops_comgr_symbol_t Symbol, tops_comgr_symbol_info_t SymbolInfo,
     void *Value) {
  DataSymbol *SymP = DataSymbol::convert(Symbol);

  if (!Value || !isSymbolInfoValid(SymbolInfo) || !SymP->DataSym)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  SymbolContext *Sym = SymP->DataSym;

  switch (SymbolInfo) {
  case TOPS_COMGR_SYMBOL_INFO_NAME_LENGTH:
    *(size_t *)Value = strlen(Sym->Name);
    return TOPS_COMGR_STATUS_SUCCESS;
  case TOPS_COMGR_SYMBOL_INFO_NAME:
    strcpy((char *)Value, Sym->Name);
    return TOPS_COMGR_STATUS_SUCCESS;
  case TOPS_COMGR_SYMBOL_INFO_TYPE:
    *(tops_comgr_symbol_type_t *)Value = Sym->Type;
    return TOPS_COMGR_STATUS_SUCCESS;
  case TOPS_COMGR_SYMBOL_INFO_SIZE:
    *(uint64_t *)Value = Sym->Size;
    return TOPS_COMGR_STATUS_SUCCESS;
  case TOPS_COMGR_SYMBOL_INFO_IS_UNDEFINED:
    *(bool *)Value = Sym->Undefined;
    return TOPS_COMGR_STATUS_SUCCESS;
  case TOPS_COMGR_SYMBOL_INFO_VALUE:
    *(uint64_t *)Value = Sym->Value;
    return TOPS_COMGR_STATUS_SUCCESS;
  }

  llvm_unreachable("invalid symbol info");
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_create_disassembly_info
    //
    (const char *IsaName,
     uint64_t (*ReadMemoryCallback)(uint64_t, char *, uint64_t, void *),
     void (*PrintInstructionCallback)(const char *, void *),
     void (*PrintAddressAnnotationCallback)(uint64_t, void *),
     tops_comgr_disassembly_info_t *DisasmInfo) {

  if (!IsaName || !metadata::isValidIsaName(IsaName) || !ReadMemoryCallback ||
      !PrintInstructionCallback || !PrintAddressAnnotationCallback ||
      !DisasmInfo)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  TargetIdentifier Ident;
  if (auto Status = parseTargetIdentifier(IsaName, Ident))
    return Status;

  ensureLLVMInitialized();

  return DisassemblyInfo::create(Ident, ReadMemoryCallback,
                                 PrintInstructionCallback,
                                 PrintAddressAnnotationCallback, DisasmInfo);
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_destroy_disassembly_info
    //
    (tops_comgr_disassembly_info_t DisasmInfo) {

  DisassemblyInfo *DI = DisassemblyInfo::convert(DisasmInfo);

  if (!DI)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  delete DI;

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_disassemble_instruction
    //
    (tops_comgr_disassembly_info_t DisasmInfo, uint64_t Address, void *UserData,
     uint64_t *Size) {

  DisassemblyInfo *DI = DisassemblyInfo::convert(DisasmInfo);
  if (!DI || !Size)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  return DI->disassembleInstruction(Address, UserData, *Size);
}

tops_comgr_status_t
// NOLINTNEXTLINE(readability-identifier-naming)
tops_comgr_demangle_symbol_name(tops_comgr_data_t MangledSymbolName,
                               tops_comgr_data_t *DemangledSymbolName) {
  DataObject *DataP = DataObject::convert(MangledSymbolName);
  if (!DataP || !DataP->Data || DataP->DataKind != TOPS_COMGR_DATA_KIND_BYTES ||
      !DemangledSymbolName) {
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
  }

  DataObject *DemangledDataP = DataObject::allocate(TOPS_COMGR_DATA_KIND_BYTES);
  if (!DemangledDataP) {
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;
  }

  DemangledDataP->setData(
      llvm::demangle(std::string(DataP->Data, DataP->Size)));
  *DemangledSymbolName = DataObject::convert(DemangledDataP);
  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_set_data_from_file_slice
    //
    (tops_comgr_data_t Data, int FD, uint64_t Offset, uint64_t Size) {
  DataObject *DataP = DataObject::convert(Data);
  if (!DataP || !DataP->hasValidDataKind())
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  auto FileHandle = sys::fs::convertFDToNativeFile(FD);
  auto BufferOrErr = MemoryBuffer::getOpenFileSlice(
      FileHandle, "" /* Name not set */, Size, Offset);
  if (BufferOrErr.getError()) {
    return TOPS_COMGR_STATUS_ERROR;
  }

  DataP->setData(std::move(*BufferOrErr));

  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t
    // NOLINTNEXTLINE(readability-identifier-naming)
    tops_comgr_lookup_code_object
    //
    (tops_comgr_data_t Data, tops_comgr_code_object_info_t *QueryList,
     size_t QueryListSize) {
  DataObject *DataP = DataObject::convert(Data);

  if (!DataP || !DataP->hasValidDataKind() ||
      !(DataP->DataKind == TOPS_COMGR_DATA_KIND_FATBIN ||
        DataP->DataKind == TOPS_COMGR_DATA_KIND_BYTES ||
        DataP->DataKind == TOPS_COMGR_DATA_KIND_EXECUTABLE))
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  if (!QueryList)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  return metadata::lookUpCodeObject(DataP, QueryList, QueryListSize);
}
