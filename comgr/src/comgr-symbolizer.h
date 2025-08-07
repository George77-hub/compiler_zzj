/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#ifndef COMGR_SYMBOLIZER_H
#define COMGR_SYMBOLIZER_H

#include "comgr.h"
#include "llvm/DebugInfo/Symbolize/DIPrinter.h"
#include "llvm/DebugInfo/Symbolize/Symbolize.h"
#include "llvm/Object/ELFObjectFile.h"
#include <memory>

using namespace llvm::symbolize;
using namespace llvm::object;

namespace COMGR {

typedef void (*PrintSymbolCallback)(const char *, void *);

struct Symbolizer {
  Symbolizer(std::unique_ptr<ObjectFile> &&CodeObject,
             PrintSymbolCallback PrintSymbol)
      : CodeObject(std::move(CodeObject)), PrintSymbol(PrintSymbol) {}

  static tops_comgr_symbolizer_info_t convert(Symbolizer *SymbolizerObj) {
    tops_comgr_symbolizer_info_t Handle = {
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(SymbolizerObj))};
    return Handle;
  }

  static const tops_comgr_symbolizer_info_t
  convert(const Symbolizer *SymbolizerObj) {
    const tops_comgr_symbolizer_info_t Handle = {
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(SymbolizerObj))};
    return Handle;
  }

  static Symbolizer *convert(tops_comgr_symbolizer_info_t SymbolizerInfo) {
    return reinterpret_cast<Symbolizer *>(SymbolizerInfo.handle);
  }

  static tops_comgr_status_t create(DataObject *CodeObjectP,
                                   PrintSymbolCallback PrintSymbol,
                                   tops_comgr_symbolizer_info_t *SymbolizeInfo);

  tops_comgr_status_t symbolize(uint64_t Address, bool IsCode, void *UserData);

private:
  // llvm symbolizer with default options
  LLVMSymbolizer SymbolizerImpl;
  std::unique_ptr<ObjectFile> CodeObject;
  PrintSymbolCallback PrintSymbol;
};
} // namespace COMGR
#endif

