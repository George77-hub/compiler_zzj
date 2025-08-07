#pragma once
#include <string>

namespace rtcu {

bool IsValidISAName(const std::string &isa_name);
const std::string &GetTriple(const std::string &isa_name);
const std::string &GetArch(const std::string &isa_name);
const std::string &GetVendor(const std::string &isa_name);
const std::string &GetOS(const std::string &isa_name);
const std::string &GetProcessor(const std::string &isa_name);
const std::string &GetMCPU(const std::string &isa_name);
const std::string &GetMArch(const std::string &isa_name);
const std::string &GetBundleTarget(const std::string &isa_name);

}  // namespace rtcu
