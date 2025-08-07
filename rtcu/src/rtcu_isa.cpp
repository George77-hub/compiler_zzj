#include "rtcu_isa.hpp"

#include <map>
#include <string>

namespace rtcu {

struct IsaInfo {
  std::string isa_name;
  std::string triple;
  std::string arch;
  std::string vendor;
  std::string os;
  std::string processor;
  std::string mcpu_opt;
  std::string march_opt;
  std::string bundle_target;
};

#define ISA_ENTRY(_arch_, _vendor_, _os_, _processor_)                        \
  {                                                                           \
#_arch_ "-" #_vendor_ "-" #_os_ "-" #_processor_, {                       \
      .isa_name = #_arch_ "-" #_vendor_ "-" #_os_ "-" #_processor_,           \
      .triple = #_arch_ "-" #_vendor_ "-" #_os_, .arch = #_arch_,             \
      .vendor = #_vendor_, .os = #_os_, .processor = #_processor_,                  \
      .mcpu_opt = "-mcpu=" #_processor_, .march_opt = "-march=" #_processor_, \
      .bundle_target =                                                        \
          "tops-" #_arch_ "-" #_vendor_ "-" #_os_ "--" #_processor_           \
    }                                                                         \
  }

static std::map<std::string, IsaInfo> isa_info_table = {
    ISA_ENTRY(dtu, enflame, tops, gcu200),
    ISA_ENTRY(dtu, enflame, tops, gcu210),
    ISA_ENTRY(dtu, enflame, tops, gcu300),
    ISA_ENTRY(gcu, enflame, tops, gcu400),
    ISA_ENTRY(gcu, enflame, tops, gcu500),
};

bool IsValidISAName(const std::string &isa_name) {
  if (isa_info_table.count(isa_name)) return true;
  return false;
}

const std::string &GetTriple(const std::string &isa_name) {
  return isa_info_table.at(isa_name).triple;
}

const std::string &GetArch(const std::string &isa_name) {
  return isa_info_table.at(isa_name).arch;
}

const std::string &GetVendor(const std::string &isa_name) {
  return isa_info_table.at(isa_name).arch;
}

const std::string &GetOS(const std::string &isa_name) {
  return isa_info_table.at(isa_name).os;
}

const std::string &GetProcessor(const std::string &isa_name) {
  return isa_info_table.at(isa_name).processor;
}

const std::string &GetMCPU(const std::string &isa_name) {
  return isa_info_table.at(isa_name).mcpu_opt;
}

const std::string &GetMArch(const std::string &isa_name) {
  return isa_info_table.at(isa_name).march_opt;
}

const std::string &GetBundleTarget(const std::string &isa_name) {
  return isa_info_table.at(isa_name).bundle_target;
}

}  // namespace rtcu
