/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#ifndef COMGR_DATA_H_
#define COMGR_DATA_H_

#include "tops_comgr.h"
#include "comgr-symbol.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/BinaryFormat/MsgPackDocument.h"
#include "llvm/Object/ObjectFile.h"

namespace COMGR {
struct DataMeta;
struct DataSymbol;

/// Update @p Dest to point to a newly allocated C-style (null terminated)
/// string with the contents of @p Src, optionally updating @p Size with the
/// length of the string (not including the null terminator).
///
/// If @p Dest is non-null, it will first be freed.
///
/// @p Src may contain null bytes.
tops_comgr_status_t setCStr(char *&Dest, llvm::StringRef Src,
                           size_t *Size = nullptr);

/// Components of a "Code Object Target Identification" string.
///
/// See https://llvm.org/docs/DTUUsage.html#code-object-target-identification
/// for details.
struct TargetIdentifier {
  llvm::StringRef Arch;
  llvm::StringRef Vendor;
  llvm::StringRef OS;
  llvm::StringRef Environ;
  llvm::StringRef Processor;
  llvm::SmallVector<llvm::StringRef, 2> Features;
};

/// Parse a "Code Object Target Identification" string into it's components.
///
/// See https://llvm.org/docs/DTUUsage.html#code-object-target-identification
/// for details.
///
/// @param IdentStr [in] The string to parse.
/// @param Ident [out] The components of the identification string.
tops_comgr_status_t parseTargetIdentifier(llvm::StringRef IdentStr,
                                         TargetIdentifier &Ident);

/// Ensure all required LLVM initialization functions have been invoked at least
/// once in this process.
void ensureLLVMInitialized();

/// Reset all `llvm::cl` options to their default values.
void clearLLVMOptions();

/// Return `true` if the kind is valid, or false otherwise.
bool isDataKindValid(tops_comgr_data_kind_t DataKind);

struct DataObject {

  // Allocate a new DataObject and return a pointer to it.
  static DataObject *allocate(tops_comgr_data_kind_t DataKind);

  // Decrement the refcount of this DataObject, and free it when it reaches 0.
  void release();

  static tops_comgr_data_t convert(DataObject *Data) {
    tops_comgr_data_t Handle = {
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Data))};
    return Handle;
  }

  static const tops_comgr_data_t convert(const DataObject *Data) {
    const tops_comgr_data_t Handle = {
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Data))};
    return Handle;
  }

  static DataObject *convert(tops_comgr_data_t Data) {
    return reinterpret_cast<DataObject *>(Data.handle);
  }

  bool hasValidDataKind() { return isDataKindValid(DataKind); }

  tops_comgr_status_t setName(llvm::StringRef Name);
  tops_comgr_status_t setData(llvm::StringRef Data);
  tops_comgr_status_t setData(std::unique_ptr<llvm::MemoryBuffer> Buffer);

  void setMetadata(DataMeta *Metadata);

  tops_comgr_data_kind_t DataKind;
  char *Data;
  char *Name;
  size_t Size;
  int RefCount;
  DataSymbol *DataSym;

private:
  std::unique_ptr<llvm::MemoryBuffer> Buffer;

  void clearData();
  // We require this type be allocated via new, specifically through calling
  // allocate, because we want to be able to `delete this` in release. To make
  // sure the type is not constructed without new, or destructed without
  // checking the reference count, we mark the constructor and destructor
  // private.
  DataObject(tops_comgr_data_kind_t Kind);
  ~DataObject();
};

/// Should be used to ensure references to transient data objects are properly
/// released when they go out of scope.
class ScopedDataObjectReleaser {
  DataObject *Obj;

public:
  ScopedDataObjectReleaser(DataObject *Obj) : Obj(Obj) {}

  ScopedDataObjectReleaser(tops_comgr_data_t Obj)
      : Obj(DataObject::convert(Obj)) {}

  ~ScopedDataObjectReleaser() { Obj->release(); }
};

struct DataSet {

  DataSet();
  ~DataSet();

  static tops_comgr_data_set_t convert(DataSet *Set) {
    tops_comgr_data_set_t Handle = {
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Set))};
    return Handle;
  }

  static const tops_comgr_data_set_t convert(const DataSet *Set) {
    const tops_comgr_data_set_t Handle = {
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Set))};
    return Handle;
  }

  static DataSet *convert(tops_comgr_data_set_t Set) {
    return reinterpret_cast<DataSet *>(Set.handle);
  }

  llvm::SmallSetVector<DataObject *, 8> DataObjects;
};

struct DataAction {
  // Some actions involving llvm we want to do it only once for the entire
  // duration of the COMGR library. Once initialized, they should never be
  // reset.

  DataAction();
  ~DataAction();

  static tops_comgr_action_info_t convert(DataAction *Action) {
    tops_comgr_action_info_t Handle = {
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Action))};
    return Handle;
  }

  static const tops_comgr_action_info_t convert(const DataAction *Action) {
    const tops_comgr_action_info_t Handle = {
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Action))};
    return Handle;
  }

  static DataAction *convert(tops_comgr_action_info_t Action) {
    return reinterpret_cast<DataAction *>(Action.handle);
  }

  tops_comgr_status_t setIsaName(llvm::StringRef IsaName);
  tops_comgr_status_t setActionPath(llvm::StringRef ActionPath);

  // Set the options to be the legacy "flat" string.
  tops_comgr_status_t setOptionsFlat(llvm::StringRef Options);
  // If the options were set via setOptionsFlag, return a reference to the
  // string (including the null terminator).
  tops_comgr_status_t getOptionsFlat(llvm::StringRef &Options);

  // Set the options to be the new list.
  tops_comgr_status_t setOptionList(llvm::ArrayRef<const char *> Options);
  // If the options were set via setOptionList, return the length of the list.
  tops_comgr_status_t getOptionListCount(size_t &Size);
  // If the options were set via setOptionList, return a reference to the
  // string at Index in the list (including the null terminator).
  tops_comgr_status_t getOptionListItem(size_t Index, llvm::StringRef &Option);

  // Return a normalized array of options, possibly splitting a flat options
  // string. If splitting, ' ' is used as a delimiter if IsDeviceLibs is false,
  // otherwise ',' is used. The returned array reference is only valid as long
  // as no other option APIs are called.
  llvm::ArrayRef<std::string> getOptions(bool IsDeviceLibs = false);

  char *IsaName;
  char *Path;
  tops_comgr_language_t Language;
  bool Logging;

private:
  bool AreOptionsList;
  std::string FlatOptions;
  std::vector<std::string> ListOptions;
};

// Elements common to all DataMeta which refer to the same "document".
struct MetaDocument {
  // The MsgPack document, which owns all memory allocated during parsing.
  llvm::msgpack::Document Document;
  // The MsgPack parser is zero-copy, so we retain a copy of the input buffer.
  std::string RawDocument;
  std::vector<std::string> RawDocumentList;
  // The old YAML parser would produce the strings "true" and "false" for
  // booleans, whereas the old MsgPack parser produced "0" and "1". The new
  // universal parser produces "true" and "false", but we need to remain
  // backwards compatible, so we set a flag when parsing MsgPack.
  bool EmitIntegerBooleans = false;
};

struct DataMeta {
  static tops_comgr_metadata_node_t convert(DataMeta *Meta) {
    tops_comgr_metadata_node_t Handle = {
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Meta))};
    return Handle;
  }

  static const tops_comgr_metadata_node_t convert(const DataMeta *Meta) {
    const tops_comgr_metadata_node_t Handle = {
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Meta))};
    return Handle;
  }

  static DataMeta *convert(tops_comgr_metadata_node_t Meta) {
    return reinterpret_cast<DataMeta *>(Meta.handle);
  }

  tops_comgr_metadata_kind_t getMetadataKind();
  // Get the canonical string representation of @p DocNode, assuming
  // it is a scalar node.
  std::string convertDocNodeToString(llvm::msgpack::DocNode DocNode);

  // This DataMeta's "meta document", shared by all instances derived from the
  // same metadata.
  std::shared_ptr<MetaDocument> MetaDoc;
  // This DataMeta's "view" into the shared llvm::msgpack::Document.
  llvm::msgpack::DocNode DocNode;
};

struct DataSymbol {
  DataSymbol(SymbolContext *DataSym);
  ~DataSymbol();

  static tops_comgr_symbol_t convert(DataSymbol *Sym) {
    tops_comgr_symbol_t Handle = {
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Sym))};
    return Handle;
  }

  static const tops_comgr_symbol_t convert(const DataSymbol *Sym) {
    const tops_comgr_symbol_t Handle = {
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Sym))};
    return Handle;
  }

  static DataSymbol *convert(tops_comgr_symbol_t Sym) {
    return reinterpret_cast<DataSymbol *>(Sym.handle);
  }

  SymbolContext *DataSym;
};

} // namespace COMGR

#endif // header guard
