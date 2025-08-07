#ifndef TOPS_COMGR_TS_INTERFACE_H
#define TOPS_COMGR_TS_INTERFACE_H

#include "llvm/ADT/StringRef.h"
// External interface

namespace TimeStatistics {

struct ProfilePoint {
  ProfilePoint(llvm::StringRef Name);
  ~ProfilePoint();
  void finish();

private:
  std::string Name = "";
  double StartTime = 0.0;
  bool isFinished = false;
};

bool InitTimeStatistics(std::string LogFile);
void StartAction(tops_comgr_action_kind_t);
void EndAction();

} // namespace TimeStatistics

#endif // TOPS_COMGR_TS_INTERFACE_H
