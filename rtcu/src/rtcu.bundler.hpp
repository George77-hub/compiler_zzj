#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace rtcu {

class Data;

int BundleFatbin(std::vector<Data *> &inputs, Data *output,
                 const std::string &target);
int UnBundleFatbin(Data *input, std::vector<Data *> &outputs,
                   const std::string &target);

uint64_t QueryBundleBufferSize(const char *buffer);

}  // namespace rtcu
