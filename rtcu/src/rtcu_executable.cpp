#include "rtcu_executable.hpp"

#include <memory>

#include "llvm/BinaryFormat/ELF.h"
#include "llvm/BinaryFormat/Magic.h"
#include "llvm/BinaryFormat/MsgPackDocument.h"
#include "llvm/Object/ELFTypes.h"
#include "rtcu_data.hpp"
#include "rtcu_kernel.hpp"

using namespace llvm;
using namespace llvm::object;

namespace rtcu {
Executable::Executable(Data *raw_data) : raw_data_(raw_data) {
  raw_data_->Retain();
}
Executable::~Executable() {
  raw_data_->Release();
  for (auto &k : kernels_) {
    delete k.second;
  }
}

int Executable::InitMetadata(ArrayRef<uint8_t> desc) {
  auto MsgPackString =
      StringRef(reinterpret_cast<const char *>(desc.data()), desc.size());
  msgpack::Document MsgPackDoc;
  if (!MsgPackDoc.readFromBlob(MsgPackString, /*Multi=*/false)) return -1;

  std::string tops_metadata_string;
  raw_string_ostream os(tops_metadata_string);
  MsgPackDoc.toYAML(os);

  fromString(os.str(), metadata_);

  return 0;
}

int Executable::Init() {
  auto mb = MemoryBuffer::getMemBuffer(
      StringRef(raw_data_->GetContent(), raw_data_->GetSize()));

  Expected<std::unique_ptr<object::ObjectFile>> obj =
      object::ObjectFile::createObjectFile(mb->getMemBufferRef());
  if (!obj) {
    errs() << "Fail to create Object\n";
    return -1;
  }

  auto elf_obj = cast<ELFObjectFile<ELF64LE>>(obj->get());
  auto elf_file = elf_obj->getELFFile();
  auto phdrs = elf_file->program_headers();

  if (!phdrs) return -1;

  // Iterate through the program headers.
  uint32_t index = 0;
  for (const auto &phdr : *phdrs) {
    if (phdr.p_type == ELF::PT_NOTE) {
      Error Err = Error::success();
      for (auto N : elf_file->notes(phdr, Err)) {
        StringRef name = N.getName();
        auto type = N.getType();
        ArrayRef<uint8_t> desc = N.getDesc();

        if (name == "TOPSDTU" && type == ELF::NT_DTU_METADATA) {
          InitMetadata(desc);
          break;
        }
      }
      continue;
    }

    if (phdr.p_type != ELF::PT_LOAD) continue;

    if (phdr.p_offset + phdr.p_filesz > elf_file->getBufSize()) return -1;

    rtcu_segment_info_t segment;

    segment.index = index++;
    segment.vaddr = phdr.p_vaddr;
    segment.offset = phdr.p_offset;
    segment.mem_size = phdr.p_memsz;
    segment.img_size = phdr.p_filesz;
    segment.data = elf_file->base() + phdr.p_offset;
    segments_.push_back(segment);
  }

  for (auto iter = elf_obj->section_begin(); iter != elf_obj->section_end();
       ++iter) {
    object::ELFSectionRef elf_sec = *iter;

    rtcu_section_info_t section;
    InitSectionInfo(elf_sec, section);
    sections_.push_back(section);
  }

  index = 0;
  for (const ELFSymbolRef &elf_sym : elf_obj->symbols()) {
    auto type = elf_sym.getELFType();
    if (type != ELF::STT_DTU_KERNEL && type != ELF::STT_COMMON &&
        type != ELF::STT_OBJECT)
      continue;

    rtcu_symbol_info_t sym_info;
    InitSymbolInfo(elf_sym, sym_info);
    symbols_.push_back(sym_info);
    symbols_name_to_index_[sym_info.name] = index++;
  }

  for (auto iter = elf_obj->section_begin(); iter != elf_obj->section_end();
       ++iter) {
    object::ELFSectionRef elf_sec = *iter;
    if (!elf_sec.relocations().empty()) {
      for (elf_relocation_iterator r = elf_sec.relocation_begin();
           r != elf_sec.relocation_end(); ++r) {
        auto s = r->getSymbol();
        if (s != elf_sec.getObject()->symbol_end()) {
          rtcu_relocation_info_t reloc;
          memset(&reloc, 0, sizeof(reloc));
          auto n = s->getName();
          if (!n) {
            errs() << "Fail to get symbol name\n";
            return -1;
          }
          uint32_t index = symbols_name_to_index_[n.get()];
          reloc.symbol = symbols_.data() + index;

          reloc.offset = r->getOffset();
          auto addend = r->getAddend();
          if (!addend) {
            errs() << "Fail to get addend\n";
            return -1;
          }
          reloc.addend = addend.get();

          auto type = r->getType();
          if (type == ELF::R_DTU_ADDR16_HI || type == ELF::R_DTU_ADDR16_HI_H ||
              type == ELF::R_DTU_ADDR16_LO_H) {
            reloc.is_addr16 = true;
          } else if (type == ELF::R_DTU_ADDR16_LO) {
            reloc.is_addr16_lo = true;
          } else if (type == ELF::R_DTU_ADDR32) {
            reloc.is_addr32 = true;
          } else if (type == ELF::R_DTU_ADDR64) {
            reloc.is_addr64 = true;
          } else {
            errs() << "Unsupported relocation type\n";
            return -1;
          }

          relocations_.push_back(reloc);
        }
      }
    }
  }

  return 0;
}

Kernel *Executable::GetKernel(const std::string &name) {
  if (kernels_.find(name) != kernels_.end()) {
    return kernels_[name];
  }
  auto index = symbols_name_to_index_.find(name);
  if (index == symbols_name_to_index_.end() ||
      index->second >= symbols_.size()) {
    return nullptr;
  }
  auto &sym = symbols_[index->second];
  auto &kernel_metadata = FindKernelMetadata(name);

  auto kernel = new Kernel(*this, sym, kernel_metadata);
  kernels_[name] = kernel;

  return kernels_[name];
}

const llvm::DTU::Kernel::Metadata &Executable::FindKernelMetadata(
    const std::string &name) {
  for (auto &kernel : metadata_.mKernels) {
    if (kernel.mName == name) {
      return kernel;
    }
  }
  assert(false && "Kernel not found");
  return metadata_.mKernels[0];
}

int Executable::InitSymbolInfo(const llvm::object::ELFSymbolRef &sym,
                               rtcu_symbol_info_t &sym_info) {
  auto N = sym.getName();
  if (!N) {
    assert(false && "Fail to get symbol name");
  }
  sym_info.name = N.get().data();

  auto sec = sym.getSection();
  if (!sec) {
    assert(false && "Fail to get symbol section");
  }
  auto section_index = sec.get()->getIndex();
  if (section_index >= sections_.size()) {
    assert(false && "Invalid section index");
  }
  sym_info.section = sections_.data() + section_index;
  sym_info.value = sym.getValue();

  auto A = sym.getAddress();
  if (!A) {
    assert(false && "Fail to get symbol address");
  }
  sym_info.address = A.get();
  sym_info.size = sym.getSize();
  sym_info.is_kernel = sym.getELFType() == ELF::STT_DTU_KERNEL;
  sym_info.is_variable = sym.getELFType() == ELF::STT_COMMON ||
                         sym.getELFType() == ELF::STT_OBJECT;
  sym_info.is_definition = sym.getELFType() != ELF::STT_COMMON;

  return 0;
}

int Executable::InitSectionInfo(const llvm::object::ELFSectionRef &elf_sec,
                                rtcu_section_info_t &sec_info) {
  auto name = elf_sec.getName();
  if (!name) {
    errs() << "Fail to get name\n";
    return -1;
  }
  sec_info.name = name.get().data();
  sec_info.index = elf_sec.getIndex();
  sec_info.addr = elf_sec.getAddress();
  sec_info.size = elf_sec.getSize();
  sec_info.offset = elf_sec.getOffset();
  sec_info.align = elf_sec.getAlignment();
  auto contents = elf_sec.getContents();
  if (!contents) {
    errs() << "Fail to get contents\n";
    return -1;
  }
  sec_info.data = (const uint8_t *)contents.get().data();
  sec_info.is_text = elf_sec.isText();
  sec_info.is_data = elf_sec.isData();
  return 0;
}

uint64_t QueryExecutableBufferSize(const char* ptr) {
  auto eclass = ptr[ELF::EI_CLASS];
  uint64_t total_size = 0;
  if (eclass == ELF::ELFCLASS32) {
    auto ehdr = reinterpret_cast<const ELF::Elf32_Ehdr*>(ptr);
    auto shdr = reinterpret_cast<const ELF::Elf32_Shdr*>(ptr + ehdr->e_shoff);

    auto max_offset = ehdr->e_shoff;
    total_size = max_offset + ehdr->e_shentsize * ehdr->e_shnum;

    for (decltype(ehdr->e_shnum) i = 0; i < ehdr->e_shnum; ++i) {
      auto cur_offset = shdr[i].sh_offset;
      if (max_offset < cur_offset) {
        max_offset = cur_offset;
        total_size = max_offset;
        if (ELF::SHT_NOBITS != shdr[i].sh_type) {
          total_size += shdr[i].sh_size;
        }
      }
    }
  } else if (eclass == ELF::ELFCLASS64) {
    auto ehdr = reinterpret_cast<const ELF::Elf64_Ehdr*>(ptr);
    auto shdr = reinterpret_cast<const ELF::Elf64_Shdr*>(ptr + ehdr->e_shoff);

    auto max_offset = ehdr->e_shoff;
    total_size = max_offset + ehdr->e_shentsize * ehdr->e_shnum;

    for (decltype(ehdr->e_shnum) i = 0; i < ehdr->e_shnum; ++i) {
      auto cur_offset = shdr[i].sh_offset;
      if (max_offset < cur_offset) {
        max_offset = cur_offset;
        total_size = max_offset;
        if (ELF::SHT_NOBITS != shdr[i].sh_type) {
          total_size += shdr[i].sh_size;
        }
      }
    }
  }
  return total_size;  
}

}  // namespace rtcu
