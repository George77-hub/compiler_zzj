/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#ifndef COMGR_SYMBOL_H_
#define COMGR_SYMBOL_H_

#include "tops_comgr.h"
#include "llvm/Object/ObjectFile.h"

namespace COMGR {

struct SymbolContext {
  SymbolContext();
  ~SymbolContext();

  tops_comgr_status_t setName(llvm::StringRef Name);

  char *Name;
  tops_comgr_symbol_type_t Type;
  uint64_t Size;
  bool Undefined;
  uint64_t Value;
};

class SymbolHelper {

public:
  tops_comgr_symbol_type_t mapToComgrSymbolType(uint8_t ELFSymbolType);

  llvm::Expected<llvm::object::OwningBinary<llvm::object::Binary>>
  createBinary(llvm::StringRef InBuffer);

  SymbolContext *createBinary(llvm::StringRef InBuffer, const char *Name,
                              tops_comgr_data_kind_t Kind);

  tops_comgr_status_t
  iterateTable(llvm::StringRef InBuffer, tops_comgr_data_kind_t Kind,
               tops_comgr_status_t (*Callback)(tops_comgr_symbol_t, void *),
               void *UserData);

}; // SymbolHelper

} // namespace COMGR

#endif
