/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#include "comgr-symbolizer.h"
#include "llvm/BinaryFormat/Magic.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/raw_ostream.h"
#include <string>

using namespace COMGR;

// static llvm::symbolize::PrinterConfig getDefaultPrinterConfig() {
  // llvm::symbolize::PrinterConfig Config;
  // Config.Pretty = true;
  // Config.Verbose = false;
  // Config.PrintFunctions = true;
  // Config.PrintAddress = false;
  // Config.SourceContextLines = 0;
  // return Config;
// }

tops_comgr_status_t
Symbolizer::create(DataObject *CodeObjectP, PrintSymbolCallback PrintSymbol,
                   tops_comgr_symbolizer_info_t *SymbolizeInfo) {
  std::unique_ptr<llvm::MemoryBuffer> Buf = llvm::MemoryBuffer::getMemBuffer(
      llvm::StringRef(CodeObjectP->Data, CodeObjectP->Size));

  if (!Buf) {
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;
  }
  auto ObjectOrErr = ObjectFile::createObjectFile(*Buf);
  if (errorToBool(ObjectOrErr.takeError())) {
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
  }
  std::unique_ptr<ObjectFile> ObjFile = std::move(ObjectOrErr.get());
  Symbolizer *SI =
      new (std::nothrow) Symbolizer(std::move(ObjFile), PrintSymbol);
  if (!SI) {
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;
  }

  *SymbolizeInfo = Symbolizer::convert(SI);
  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t Symbolizer::symbolize(uint64_t Address, bool IsCode,
                                         void *UserData) {

  std::string Result;
  // llvm::raw_string_ostream OS(Result);
  // llvm::symbolize::PrinterConfig Config = getDefaultPrinterConfig();
  // llvm::symbolize::Request Request{"", Address};
  // auto Printer = std::make_unique<llvm::symbolize::LLVMPrinter>(OS, OS, Config);

  // if (IsCode) {
    // auto ResOrErr = SymbolizerImpl.symbolizeInlinedCode(
        // *CodeObject, {Address, llvm::object::SectionedAddress::UndefSection});
    // Printer->print(Request, ResOrErr ? ResOrErr.get() : llvm::DIInliningInfo());
  // } else { // data
    // auto ResOrErr = SymbolizerImpl.symbolizeData(
        // *CodeObject, {Address, llvm::object::SectionedAddress::UndefSection});
    // Printer->print(Request, ResOrErr ? ResOrErr.get() : llvm::DIGlobal());
  // }

  PrintSymbol(Result.c_str(), UserData);
  return TOPS_COMGR_STATUS_SUCCESS;
}
