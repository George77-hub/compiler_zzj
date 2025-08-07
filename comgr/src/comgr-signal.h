/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#ifndef COMGR_SIGNAL_H
#define COMGR_SIGNAL_H

#include "comgr.h"

namespace COMGR {
namespace signal {

/// Save all signal handlers which are currently registered.
tops_comgr_status_t saveHandlers();

/// Restore all saved signal handlers.
tops_comgr_status_t restoreHandlers();

} // namespace signal
} // namespace COMGR

#endif // COMGR_SIGNAL_H
