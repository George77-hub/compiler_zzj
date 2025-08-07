/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#ifndef COMGR_ENV_H
#define COMGR_ENV_H

#include "llvm/ADT/StringRef.h"

namespace COMGR {
namespace env {

/// Return whether the environment requests temps be saved.
bool shouldSaveTemps();

/// If the environment requests logs be redirected, return the string identifier
/// of where to redirect. Otherwise return @p None.
llvm::Optional<llvm::StringRef> getRedirectLogs();

/// Return whether the environment requests verbose logging.
bool shouldEmitVerboseLogs();

/// Return whether the environment requests time statistics collection.
bool needTimeStatistics();

/// If environment variable ROCM_PATH is set, return the environment varaible,
/// otherwise return the default ROCM path.
llvm::StringRef getROCMPath();

/// If environment variable TOPS_PATH is set, return the environment variable,
/// otherwise return the default TOPS path.
llvm::StringRef getTOPSPath();

/// If environment variable LLVM_PATH is set, return the environment variable,
/// otherwise return the default LLVM path.
llvm::StringRef getLLVMPath();

/// If environment variable KERNEL_RT_PATH is set, return the environment variable,
/// otherwise return the default KERNE_RT path.
llvm::StringRef getKERNELRTPath();

} // namespace env
} // namespace COMGR

#endif // COMGR_ENV_H
