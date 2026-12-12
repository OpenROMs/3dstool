#include "n3dstool/reader.h"

#include <cstdio>
#include <cstring>
#include <filesystem>

#include "n3dstool/crypto.h"

namespace n3d {

namespace fs = std::filesystem;

void FirmView::load(const std::shared_ptr<ByteSource>& source, uint64_t offset) {
  src = source;
  base = offset;
  if (offset > src->size() || src->size() - offset < sizeof(FirmHeader))
    fail("FIRM is too small");
  src->read(offset, &hdr, sizeof(hdr));
  if (std::memcmp(&hdr.magic, "FIRM", 4) != 0) fail("not a FIRM image");
}

void print_firm_info(const FirmView& view, bool verbose) {
  std::printf("FIRM\n");
  std::printf("  Priority:       0x%x\n", view.hdr.priority.get());
  std::printf("  ARM11 entry:    0x%08x\n", view.hdr.entry_arm11.get());
  std::printf("  ARM9 entry:     0x%08x\n", view.hdr.entry_arm9.get());
  for (size_t i = 0; i < 4; ++i) {
    const FirmSection& section = view.hdr.sections[i];
    if (section.size == 0) continue;
    std::printf("  Section %zu: offset=0x%x address=0x%08x size=0x%x copy=%u\n", i,
                section.offset.get(), section.address.get(), section.size.get(),
                section.copy_method.get());
    if (verbose) std::printf("    sha256=%s\n", to_hex(section.hash, 0x20).c_str());
  }
}

void extract_firm(const FirmView& view, const ExtractOptions& opts) {
  const fs::path out(opts.output);
  fs::create_directories(out);
  for (size_t i = 0; i < 4; ++i) {
    const FirmSection& section = view.hdr.sections[i];
    if (section.size == 0) continue;
    const Bytes data = view.src->read(view.base + section.offset.get(), section.size.get());
    write_file((out / ("section" + std::to_string(i) + ".bin")).string(), data);
  }
}

int verify_firm(const FirmView& view, bool verbose) {
  int failures = 0;
  for (size_t i = 0; i < 4; ++i) {
    const FirmSection& section = view.hdr.sections[i];
    if (section.size == 0) continue;
    const Bytes data = view.src->read(view.base + section.offset.get(), section.size.get());
    const auto digest = sha256(data);
    if (std::memcmp(digest.data(), section.hash, 0x20) != 0) {
      std::printf("  [FAIL] section %zu hash mismatch\n", i);
      ++failures;
    } else if (verbose) {
      std::printf("  [ OK ] section %zu\n", i);
    }
  }
  return failures == 0 ? 0 : 1;
}

}  // namespace n3d
