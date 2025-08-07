/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#ifndef COMGR_DEVICE_LIBS_H
#define COMGR_DEVICE_LIBS_H

#include "tops_comgr.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"
#include <tuple>

namespace COMGR {

struct DataAction;
struct DataSet;

tops_comgr_status_t addPrecompiledHeaders(DataAction *ActionInfo,
                                         DataSet *ResultSet);

tops_comgr_status_t addDeviceLibraries(DataAction *ActionInfo,
                                      DataSet *ResultSet);

llvm::ArrayRef<std::tuple<llvm::StringRef, llvm::StringRef>>
getDeviceLibraries();

} // namespace COMGR

#endif // COMGR_DEVICE_LIBS_H
