/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#include "comgr-signal.h"
#include "llvm/ADT/STLExtras.h"
#include <csignal>
#include <mutex>

namespace COMGR {
namespace signal {

#ifndef _MSC_VER
static const int Signals[] = {SIGHUP,
                              SIGINT,
                              SIGPIPE,
                              SIGTERM,
                              SIGUSR1,
                              SIGUSR2,
                              SIGILL,
                              SIGTRAP,
                              SIGABRT,
                              SIGFPE,
                              SIGBUS,
                              SIGSEGV,
                              SIGQUIT
#ifdef SIGSYS
                              ,
                              SIGSYS
#endif
#ifdef SIGXCPU
                              ,
                              SIGXCPU
#endif
#ifdef SIGXFSZ
                              ,
                              SIGXFSZ
#endif
#ifdef SIGEMT
                              ,
                              SIGEMT
#endif
#ifdef SIGINFO
                              ,
                              SIGINFO
#endif
};

static const unsigned NumSigs = llvm::array_lengthof(Signals);

static struct sigaction SigActions[NumSigs];
static std::mutex SigActionsMutex;
#endif // _MSC_VER

tops_comgr_status_t saveHandlers() {
#ifndef _MSC_VER
  std::lock_guard<std::mutex> Lock(SigActionsMutex);
  for (unsigned I = 0; I < NumSigs; ++I) {
    int Status = sigaction(Signals[I], nullptr, &SigActions[I]);

    if (Status)
      return TOPS_COMGR_STATUS_ERROR;
  }
#endif
  return TOPS_COMGR_STATUS_SUCCESS;
}

tops_comgr_status_t restoreHandlers() {
#ifndef _MSC_VER
  std::lock_guard<std::mutex> Lock(SigActionsMutex);
  for (unsigned I = 0; I < NumSigs; ++I) {
    int Status = sigaction(Signals[I], &SigActions[I], nullptr);

    if (Status)
      return TOPS_COMGR_STATUS_ERROR;
  }
#endif
  return TOPS_COMGR_STATUS_SUCCESS;
}

} // namespace signal
} // namespace COMGR
