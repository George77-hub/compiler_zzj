/*
 * Copyright 2022 Enflame. All Rights Reserved.
 */

#include "comgr-device-libs.h"
#include "comgr.h"
#include "llvm/ADT/StringSwitch.h"
#include <cstdint>

using namespace llvm;

namespace COMGR {

static tops_comgr_status_t addObject(DataSet *DataSet,
                                    tops_comgr_data_kind_t Kind,
                                    const char *Name, const void *Data,
                                    size_t Size) {
  DataObject *Obj = DataObject::allocate(Kind);
  if (!Obj)
    return TOPS_COMGR_STATUS_ERROR_OUT_OF_RESOURCES;
  if (auto Status = Obj->setName(Name))
    return Status;
  if (auto Status =
          Obj->setData(StringRef(reinterpret_cast<const char *>(Data), Size)))
    return Status;
  DataSet->DataObjects.insert(Obj);
  return TOPS_COMGR_STATUS_SUCCESS;
}

// peng.shu
__attribute__((unused)) static tops_comgr_status_t
addOCLCObject(DataSet *DataSet,
              std::tuple<const char *, const void *, size_t> OCLCLib) {
  return addObject(DataSet, TOPS_COMGR_DATA_KIND_BC, std::get<0>(OCLCLib),
                   std::get<1>(OCLCLib), std::get<2>(OCLCLib));
}

tops_comgr_status_t addPrecompiledHeaders(DataAction *ActionInfo,
                                         DataSet *ResultSet) {
  switch (ActionInfo->Language) {
  case TOPS_COMGR_LANGUAGE_OPENCL_1_2:
    return addObject(ResultSet, TOPS_COMGR_DATA_KIND_PRECOMPILED_HEADER,
                     "opencl1.2-c.pch", nullptr, 0);
  case TOPS_COMGR_LANGUAGE_OPENCL_2_0:
    return addObject(ResultSet, TOPS_COMGR_DATA_KIND_PRECOMPILED_HEADER,
                     "opencl2.0-c.pch", nullptr, 0);
  default:
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
  }
}

tops_comgr_status_t addDeviceLibraries(DataAction *ActionInfo,
                                      DataSet *ResultSet) {
  if (ActionInfo->Language != TOPS_COMGR_LANGUAGE_OPENCL_1_2 &&
      ActionInfo->Language != TOPS_COMGR_LANGUAGE_OPENCL_2_0 &&
      ActionInfo->Language != TOPS_COMGR_LANGUAGE_TOPS)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  if (ActionInfo->IsaName == nullptr)
    return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;

  if (ActionInfo->Language == TOPS_COMGR_LANGUAGE_TOPS) {
    // No device lib to add for tops
  } else {
    if (auto Status = addObject(ResultSet, TOPS_COMGR_DATA_KIND_BC,
                                "opencl_lib.bc", nullptr, 0))
      return Status;
  }

  // if (auto Status = addObject(ResultSet, TOPS_COMGR_DATA_KIND_BC, "ocml_lib.bc",
                              // nullptr, 0))
    // return Status;
  // if (auto Status = addObject(ResultSet, TOPS_COMGR_DATA_KIND_BC, "ockl_lib.bc",
                              // nullptr, 0))
    // return Status;

  // TargetIdentifier Ident;
  // if (auto Status = parseTargetIdentifier(ActionInfo->IsaName, Ident))
    // return Status;
  // if (!Ident.Processor.consume_front("gfx"))
    // return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
  // auto IsaVersion = get_oclc_isa_version(Ident.Processor);
  // if (!std::get<0>(IsaVersion))
    // report_fatal_error(Twine("Missing device library for gfx") +
                       // Ident.Processor);
  // if (auto Status = addOCLCObject(ResultSet, IsaVersion))
    // return Status;

  // bool CorrectlyRoundedSqrt = false, DazOpt = false, FiniteOnly = false,
       // UnsafeMath = false, Wavefrontsize64 = false;
  // for (auto &Option : ActionInfo->getOptions(true)) {
    // bool *Flag = StringSwitch<bool *>(Option)
                     // .Case("correctly_rounded_sqrt", &CorrectlyRoundedSqrt)
                     // .Case("daz_opt", &DazOpt)
                     // .Case("finite_only", &FiniteOnly)
                     // .Case("unsafe_math", &UnsafeMath)
                     // .Case("wavefrontsize64", &Wavefrontsize64)
                     // .Default(nullptr);
    // // It is invalid to provide an unknown option and to repeat an option.
    // if (!Flag || *Flag)
      // return TOPS_COMGR_STATUS_ERROR_INVALID_ARGUMENT;
    // *Flag = true;
  // }

  // if (auto Status = addOCLCObject(
          // ResultSet, get_oclc_correctly_rounded_sqrt(CorrectlyRoundedSqrt)))
    // return Status;
  // if (auto Status = addOCLCObject(ResultSet, get_oclc_daz_opt(DazOpt)))
    // return Status;
  // if (auto Status = addOCLCObject(ResultSet, get_oclc_finite_only(FiniteOnly)))
    // return Status;
  // if (auto Status = addOCLCObject(ResultSet, get_oclc_unsafe_math(UnsafeMath)))
    // return Status;
  // if (auto Status =
          // addOCLCObject(ResultSet, get_oclc_wavefrontsize64(Wavefrontsize64)))
    // return Status;

  return TOPS_COMGR_STATUS_SUCCESS;
}

} // namespace COMGR
