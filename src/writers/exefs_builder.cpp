#include "n3dstool/writer.h"

#include <cstring>

#include "n3dstool/exefs.h"

namespace n3d {

Bytes build_exefs(const std::vector<ExeFsInput>& files, uint32_t block_size) {
  if (files.size() > 8) fail("ExeFS supports at most 8 files");
  std::vector<const ExeFsInput*> used;
  for (const ExeFsInput& file : files) {
    if (file.name.empty()) fail("ExeFS file name must not be empty");
    if (file.name.size() > 8) fail("ExeFS file name is longer than 8 bytes: " + file.name);
    used.push_back(&file);
  }
  if (used.empty()) return {};

  std::vector<uint32_t> offsets(used.size(), 0);
  uint64_t total = sizeof(ExeFsHeader);
  for (size_t i = 0; i < used.size(); ++i) {
    offsets[i] = static_cast<uint32_t>(total - sizeof(ExeFsHeader));
    total += align_up64(used[i]->data.size(), block_size);
  }

  Bytes out(static_cast<size_t>(total), 0);
  ExeFsHeader header{};
  for (size_t i = 0; i < used.size(); ++i) {
    std::memcpy(header.files[i].name, used[i]->name.data(), used[i]->name.size());
    header.files[i].offset = offsets[i];
    header.files[i].size = static_cast<uint32_t>(used[i]->data.size());
    const auto digest = sha256(used[i]->data);
    std::memcpy(header.hashes[7 - i], digest.data(), digest.size());
    if (!used[i]->data.empty()) {
      std::memcpy(out.data() + sizeof(ExeFsHeader) + offsets[i], used[i]->data.data(),
                  used[i]->data.size());
    }
  }
  std::memcpy(out.data(), &header, sizeof(header));
  return out;
}

}  // namespace n3d
