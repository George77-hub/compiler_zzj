#include "rtcu_bundler.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <system_error>
#include <utility>

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/ADT/Triple.h"
#include "llvm/Object/Binary.h"
#include "llvm/Object/ObjectFile.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Errc.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/ErrorOr.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/Signals.h"
#include "llvm/Support/StringSaver.h"
#include "llvm/Support/WithColor.h"
#include "llvm/Support/raw_ostream.h"
#include "rtcu_data.hpp"
#include "rtcu_isa.hpp"

using namespace llvm;
using namespace llvm::object;

namespace rtcu {

#define OFFLOAD_BUNDLER_MAGIC_STR "__CLANG_OFFLOAD_BUNDLE__"

static uint64_t Read8byteIntegerFromBuffer(StringRef Buffer, size_t pos) {
  uint64_t Res = 0;
  const char *Data = Buffer.data();

  for (unsigned i = 0; i < 8; ++i) {
    Res <<= 8;
    uint64_t Char = (uint64_t)Data[pos + 7 - i];
    Res |= 0xffu & Char;
  }
  return Res;
}

/// Write 8-byte integers to a buffer in little-endian format.
static void Write8byteIntegerToBuffer(raw_ostream &OS, uint64_t Val) {
  for (unsigned i = 0; i < 8; ++i) {
    char Char = (char)(Val & 0xffu);
    OS.write(&Char, 1);
    Val >>= 8;
  }
}

class BundleHandler {
  /// Information about the bundles extracted from the header.
  struct BundleInfo final {
    /// Size of the bundle.
    uint64_t Size = 0u;
    /// Offset at which the bundle starts in the bundled file.
    uint64_t Offset = 0u;

    BundleInfo() {}
    BundleInfo(uint64_t Size, uint64_t Offset) : Size(Size), Offset(Offset) {}
  };

  /// Map between a triple and the corresponding bundle information.
  StringMap<BundleInfo> BundlesInfo;

  /// Iterator for the bundle information that is being read.
  StringMap<BundleInfo>::iterator CurBundleInfo;
  StringMap<BundleInfo>::iterator NextBundleInfo;

 public:
  BundleHandler() {}
  ~BundleHandler() {}

  uint64_t GetSize(const char* buffer) {
    uint64_t total_size = 0;
    size_t ReadChars = sizeof(OFFLOAD_BUNDLER_MAGIC_STR) - 1;
    // Check if no magic was found.
    StringRef Magic(buffer, sizeof(OFFLOAD_BUNDLER_MAGIC_STR) - 1);
    if (!Magic.equals(OFFLOAD_BUNDLER_MAGIC_STR)) return 0;

    uint64_t NumberOfBundles = Read8byteIntegerFromBuffer(StringRef(buffer), ReadChars);
    ReadChars += 8;
    for (uint64_t i = 0; i < NumberOfBundles; ++i) {
      ReadChars += 8;

      uint64_t Size = Read8byteIntegerFromBuffer(StringRef(buffer), ReadChars);
      ReadChars += 8;

      uint64_t TripleSize = Read8byteIntegerFromBuffer(StringRef(buffer), ReadChars);
      ReadChars += 8;

      StringRef Triple(&buffer[ReadChars], TripleSize);
      ReadChars += TripleSize;

      total_size += Size;
    }
    total_size += ReadChars;

    return total_size;  
  }

  Error ReadHeader(MemoryBuffer &Input) {
    StringRef FC = Input.getBuffer();

    // Initialize the current bundle with the end of the container.
    CurBundleInfo = BundlesInfo.end();

    // Check if buffer is smaller than magic string.
    size_t ReadChars = sizeof(OFFLOAD_BUNDLER_MAGIC_STR) - 1;
    if (ReadChars > FC.size()) return Error::success();

    // Check if no magic was found.
    StringRef Magic(FC.data(), sizeof(OFFLOAD_BUNDLER_MAGIC_STR) - 1);
    if (!Magic.equals(OFFLOAD_BUNDLER_MAGIC_STR)) return Error::success();

    // Read number of bundles.
    if (ReadChars + 8 > FC.size()) return Error::success();

    uint64_t NumberOfBundles = Read8byteIntegerFromBuffer(FC, ReadChars);
    ReadChars += 8;

    // Read bundle offsets, sizes and triples.
    for (uint64_t i = 0; i < NumberOfBundles; ++i) {
      // Read offset.
      if (ReadChars + 8 > FC.size()) return Error::success();

      uint64_t Offset = Read8byteIntegerFromBuffer(FC, ReadChars);
      ReadChars += 8;

      // Read size.
      if (ReadChars + 8 > FC.size()) return Error::success();

      uint64_t Size = Read8byteIntegerFromBuffer(FC, ReadChars);
      ReadChars += 8;

      // Read triple size.
      if (ReadChars + 8 > FC.size()) return Error::success();

      uint64_t TripleSize = Read8byteIntegerFromBuffer(FC, ReadChars);
      ReadChars += 8;

      // Read triple.
      if (ReadChars + TripleSize > FC.size()) return Error::success();

      StringRef Triple(&FC.data()[ReadChars], TripleSize);
      ReadChars += TripleSize;

      // Check if the offset and size make sense.
      if (!Offset || Offset + Size > FC.size()) return Error::success();

      assert(BundlesInfo.find(Triple) == BundlesInfo.end() &&
             "Triple is duplicated??");
      BundlesInfo[Triple] = BundleInfo(Size, Offset);
    }
    // Set the iterator to where we will start to read.
    CurBundleInfo = BundlesInfo.end();
    NextBundleInfo = BundlesInfo.begin();
    return Error::success();
  }

  Expected<Optional<StringRef>> ReadBundleStart(MemoryBuffer &Input) {
    if (NextBundleInfo == BundlesInfo.end()) return None;
    CurBundleInfo = NextBundleInfo++;
    return CurBundleInfo->first();
  }

  Error ReadBundleEnd(MemoryBuffer &Input) {
    assert(CurBundleInfo != BundlesInfo.end() && "Invalid reader info!");
    return Error::success();
  }

  Error ReadBundle(raw_ostream &OS, MemoryBuffer &Input) {
    assert(CurBundleInfo != BundlesInfo.end() && "Invalid reader info!");
    StringRef FC = Input.getBuffer();
    OS.write(FC.data() + CurBundleInfo->second.Offset,
             CurBundleInfo->second.Size);
    return Error::success();
  }

  Error WriteHeader(raw_ostream &OS,
                    ArrayRef<std::unique_ptr<MemoryBuffer>> Inputs,
                    ArrayRef<StringRef> TargetNames) {
    // Compute size of the header.
    uint64_t HeaderSize = 0;

    HeaderSize += sizeof(OFFLOAD_BUNDLER_MAGIC_STR) - 1;
    HeaderSize += 8;  // Number of Bundles

    for (auto &T : TargetNames) {
      HeaderSize += 3 * 8;  // Bundle offset, Size of bundle and size of triple.
      HeaderSize += T.size();  // The triple.
    }

    // Write to the buffer the header.
    OS << OFFLOAD_BUNDLER_MAGIC_STR;

    Write8byteIntegerToBuffer(OS, TargetNames.size());

    unsigned Idx = 0;
    for (auto &T : TargetNames) {
      MemoryBuffer &MB = *Inputs[Idx++];
      // Bundle offset.
      Write8byteIntegerToBuffer(OS, HeaderSize);
      // Size of the bundle (adds to the next bundle's offset)
      Write8byteIntegerToBuffer(OS, MB.getBufferSize());
      HeaderSize += MB.getBufferSize();
      // Size of the triple
      Write8byteIntegerToBuffer(OS, T.size());
      // Triple
      OS << T;
    }
    return Error::success();
  }

  Error WriteBundleStart(raw_ostream &OS, StringRef TargetTriple) {
    return Error::success();
  }

  Error WriteBundleEnd(raw_ostream &OS, StringRef TargetTriple) {
    return Error::success();
  }

  Error WriteBundle(raw_ostream &OS, MemoryBuffer &Input) {
    OS.write(Input.getBufferStart(), Input.getBufferSize());
    return Error::success();
  }
};

static std::unique_ptr<BundleHandler> CreateBundleHandler() {
  return std::make_unique<BundleHandler>();
}

int BundleFatbin(std::vector<Data *> &inputs, Data *output,
                 const std::string &target) {
  std::error_code EC;

  SmallVector<char, 128> output_vec;
  // Create a raw_svector_ostream from the SmallVector
  raw_svector_ostream output_stream(output_vec);

  // Get the file handler. We use the host buffer as reference.
  Expected<std::unique_ptr<BundleHandler>> BundleHandlerOrErr = CreateBundleHandler();
  if (!BundleHandlerOrErr) return -1;

  std::unique_ptr<BundleHandler> &FH = *BundleHandlerOrErr;
  assert(FH);

  SmallVector<std::unique_ptr<MemoryBuffer>, 8u> input_buffers;
  SmallVector<StringRef, 8> input_targets;

  ErrorOr<std::unique_ptr<MemoryBuffer>> host_buffer =
      MemoryBuffer::getMemBuffer("");
  std::string host_target = "host-x86_64-unknown-linux";
  input_buffers.emplace_back(std::move(*host_buffer));
  input_targets.emplace_back(host_target);
  for (auto I : inputs) {
    if (I->GetKind() != RTCU_DATA_KIND_EXECUTABLE) continue;
    auto membuf =
        MemoryBuffer::getMemBuffer(StringRef(I->GetContent(), I->GetSize()));
    input_buffers.emplace_back(std::move(membuf));
    input_targets.emplace_back(target);
  }

  // Write header.
  if (Error Err = FH->WriteHeader(output_stream, input_buffers, input_targets))
    return -1;

  // Write all bundles along with the start/end markers. If an error was found
  // writing the end of the bundle component, abort the bundle writing.
  auto input = input_buffers.begin();
  for (auto &triple : input_targets) {
    if (Error Err = FH->WriteBundleStart(output_stream, triple)) return -1;
    if (Error Err = FH->WriteBundle(output_stream, **input)) return -1;
    if (Error Err = FH->WriteBundleEnd(output_stream, triple)) return -1;
    ++input;
  }

  output->SetContent(output_stream.str().data(), output_stream.str().size());

  return 0;
}

int UnBundleFatbin(Data *input, std::vector<Data *> &outputs,
                   const std::string &target) {
  auto Input = MemoryBuffer::getMemBuffer(
      StringRef(input->GetContent(), input->GetSize()));

  Expected<std::unique_ptr<BundleHandler>> BundleHandlerOrErr = CreateBundleHandler();
  if (!BundleHandlerOrErr) return -1;

  std::unique_ptr<BundleHandler> &FH = *BundleHandlerOrErr;
  assert(FH);

  // Read the header of the bundled file.
  if (Error Err = FH->ReadHeader(*Input)) return -1;

  while (1) {
    Expected<Optional<StringRef>> CurTripleOrErr = FH->ReadBundleStart(*Input);
    if (!CurTripleOrErr) return -1;

    // We don't have more bundles.
    if (!*CurTripleOrErr) break;

    StringRef CurTriple = **CurTripleOrErr;
    assert(!CurTriple.empty());

    // Check if the output file can be opened and copy the bundle to it.
    SmallVector<char, 128> output_vec;
    // Create a raw_svector_ostream from the SmallVector
    raw_svector_ostream output_stream(output_vec);

    if (Error Err = FH->ReadBundle(output_stream, *Input)) return -1;
    if (Error Err = FH->ReadBundleEnd(*Input)) return -1;

    Data *data = nullptr;
    if (CurTriple == GetBundleTarget(target)) {
      data = new Data(CurTriple.str(), RTCU_DATA_KIND_EXECUTABLE);
      data->SetContent(output_stream.str().data(), output_stream.str().size());
      outputs.push_back(data);
      return 0;
    }
  }

  return -1;
}

uint64_t QueryBundleBufferSize(const char *buffer) {
  Expected<std::unique_ptr<BundleHandler>> BundleHandlerOrErr = CreateBundleHandler();
  if (!BundleHandlerOrErr) return -1;

  std::unique_ptr<BundleHandler> &FH = *BundleHandlerOrErr;
  assert(FH);

  return FH->GetSize(buffer);
}

}  // namespace rtcu
