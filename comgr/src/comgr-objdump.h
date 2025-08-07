/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#ifndef COMGR_OBJDUMP_H
#define COMGR_OBJDUMP_H

#include "comgr.h"
#include "llvm/DebugInfo/DIContext.h"
#include "llvm/Object/Archive.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Compiler.h"
#include "llvm/Support/DataTypes.h"
#include "llvm/ADT/Optional.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/BinaryFormat/XCOFF.h"
#include <cstdint>
#include <memory>
#include <vector>

namespace llvm {

struct XCOFFSymbolInfo {
  Optional<XCOFF::StorageMappingClass> StorageMappingClass;
  Optional<uint32_t> Index;
  bool IsLabel;
  XCOFFSymbolInfo(Optional<XCOFF::StorageMappingClass> Smc,
                  Optional<uint32_t> Idx, bool Label)
      : StorageMappingClass(Smc), Index(Idx), IsLabel(Label) {}
};

struct SymbolInfoTy {
  uint64_t Addr;
  StringRef Name;
  union {
    uint8_t Type;
    XCOFFSymbolInfo XCOFFSymInfo;
  };

private:
  bool IsXCOFF;

public:
  SymbolInfoTy(uint64_t Addr, StringRef Name,
               Optional<XCOFF::StorageMappingClass> Smc, Optional<uint32_t> Idx,
               bool Label)
      : Addr(Addr), Name(Name), XCOFFSymInfo(Smc, Idx, Label), IsXCOFF(true) {}
  SymbolInfoTy(uint64_t Addr, StringRef Name, uint8_t Type)
      : Addr(Addr), Name(Name), Type(Type), IsXCOFF(false) {}
  bool isXCOFF() const { return IsXCOFF; }

private:
  friend bool operator<(const SymbolInfoTy &P1, const SymbolInfoTy &P2) {
    assert(P1.IsXCOFF == P2.IsXCOFF &&
           "P1.IsXCOFF should be equal to P2.IsXCOFF.");
    if (P1.IsXCOFF)
      return std::tie(P1.Addr, P1.Name) < std::tie(P2.Addr, P2.Name);
    else
      return std::tie(P1.Addr, P1.Name, P1.Type) <
             std::tie(P2.Addr, P2.Name, P2.Type);
  }
};

using SectionSymbolsTy = std::vector<SymbolInfoTy>;

class StringRef;

namespace object {
class COFFObjectFile;
class COFFImportFile;
class MachOObjectFile;
class ObjectFile;
class Archive;
class RelocationRef;
} // namespace object

class DisassemHelper {
private:
  raw_ostream &OutS;
  raw_ostream &ErrS;

  void DisassembleObject(const object::ObjectFile *Obj, bool InlineRelocs);
  void PrintUnwindInfo(const object::ObjectFile *o);
  void printExportsTrie(const object::ObjectFile *o);
  void printRebaseTable(object::ObjectFile *o);
  void printBindTable(object::ObjectFile *o);
  void printLazyBindTable(object::ObjectFile *o);
  void printWeakBindTable(object::ObjectFile *o);
  void printRawClangAST(const object::ObjectFile *o);
  void PrintRelocations(const object::ObjectFile *o);
  void PrintSectionHeaders(const object::ObjectFile *o);
  void PrintSectionContents(const object::ObjectFile *o);
  void PrintSymbolTable(const object::ObjectFile *o, StringRef ArchiveName,
                        StringRef ArchitectureName = StringRef());
  void printFaultMaps(const object::ObjectFile *Obj);
  void printPrivateFileHeaders(const object::ObjectFile *o, bool onlyFirst);

  void DumpObject(object::ObjectFile *o, const object::Archive *a);
  void DumpArchive(const object::Archive *a);
  void DumpInput(StringRef file);

  void printELFFileHeader(const object::ObjectFile *Obj);

public:
  DisassemHelper(raw_ostream &OutS, raw_ostream &ErrS)
      : OutS(OutS), ErrS(ErrS) {}

  tops_comgr_status_t disassembleAction(StringRef Input,
                                       ArrayRef<std::string> Options);
}; // DisassemHelper

} // end namespace llvm

#endif
