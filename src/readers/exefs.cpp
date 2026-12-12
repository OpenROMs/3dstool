#include "n3dstool/reader.h"

#include <cstdio>
#include <cstring>
#include <filesystem>

#include "n3dstool/crypto.h"

namespace n3d {

namespace fs = std::filesystem;

void ExeFsView::load(const std::shared_ptr<ByteSource>& source, uint64_t offset,
                     uint64_t total) {
  src = source;
  base = offset;
  files.clear();
  if (total < sizeof(ExeFsHeader)) fail("ExeFS is too small");
  src->read(base, &hdr, sizeof(hdr));
  for (size_t i = 0; i < 8; ++i) {
    const ExeFsFileEntry& entry = hdr.files[i];
    char name[9] = {0};
    std::memcpy(name, entry.name, 8);
    const std::string entry_name(name);
    if (entry_name.empty() && entry.size == 0) continue;
    if (entry.offset > total - sizeof(ExeFsHeader) ||
        entry.size > total - sizeof(ExeFsHeader) - entry.offset) {
      fail("ExeFS entry '" + entry_name + "' is outside the ExeFS region");
    }
    ExeFsFile file;
    file.name = entry_name;
    file.offset = base + sizeof(ExeFsHeader) + entry.offset;
    file.size = entry.size;
    std::memcpy(file.hash.data(), hdr.hashes[7 - i], 32);
    Bytes data = src->read(file.offset, file.size);
    const auto digest = sha256(data);
    file.hash_valid = std::memcmp(digest.data(), file.hash.data(), 32) == 0;
    files.push_back(std::move(file));
  }
}

void print_exefs_info(const ExeFsView& view, bool verbose) {
  std::printf("ExeFS\n");
  std::printf("  Files: %zu\n", view.files.size());
  for (const ExeFsFile& file : view.files) {
    std::printf("  %-8s offset=0x%08llx size=0x%08x hash=%s\n", file.name.c_str(),
                static_cast<unsigned long long>(file.offset), file.size,
                file.hash_valid ? "ok" : "bad");
    if (verbose) std::printf("    sha256=%s\n", to_hex(file.hash.data(), 32).c_str());
  }
}

int verify_exefs(const ExeFsView& view, bool verbose) {
  int failures = 0;
  for (const ExeFsFile& file : view.files) {
    if (!file.hash_valid) {
      std::printf("  [FAIL] %s: SHA-256 mismatch\n", file.name.c_str());
      ++failures;
    } else if (verbose) {
      std::printf("  [ OK ] %s\n", file.name.c_str());
    }
  }
  return failures == 0 ? 0 : 1;
}

void extract_exefs(const ExeFsView& view, const ExtractOptions& opts) {
  const fs::path out(opts.output);
  fs::create_directories(out);
  for (const ExeFsFile& file : view.files) {
    std::string name = file.name;
    for (char& c : name) {
      if (c == '/' || c == '\\') c = '_';
    }
    if (name.empty() || name == "." || name == "..") continue;
    // Zero-length entries are still created; continuing after them is the fix
    // for the upstream empty-file extraction bug.
    const Bytes data = view.src->read(file.offset, file.size);
    write_file((out / name).string(), data);
  }
}

}  // namespace n3d
