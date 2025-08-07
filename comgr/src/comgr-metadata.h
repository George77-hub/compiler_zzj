/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#ifndef COMGR_METADATA_H
#define COMGR_METADATA_H

#include "comgr.h"
#include "llvm/Support/TargetRegistry.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Target/TargetOptions.h"

namespace COMGR {
namespace metadata {

tops_comgr_status_t getMetadataRoot(DataObject *DataP, DataMeta *MetaP);

size_t getIsaCount();

const char *getIsaName(size_t Index);

tops_comgr_status_t getIsaMetadata(llvm::StringRef IsaName,
                                  llvm::msgpack::Document &MetaP);

bool isValidIsaName(llvm::StringRef IsaName);

tops_comgr_status_t getElfIsaName(DataObject *DataP, std::string &IsaName);

tops_comgr_status_t lookUpCodeObject(DataObject *DataP,
                                    tops_comgr_code_object_info_t *QueryList,
                                    size_t QueryListsize);

tops_comgr_status_t getIsaIndex(const llvm::StringRef IsaName, size_t &Index);

bool isSupportedFeature(size_t IsaIndex, llvm::StringRef Feature);

} // namespace metadata
} // namespace COMGR

#endif
