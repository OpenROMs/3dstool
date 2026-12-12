#include "n3dstool/writer.h"

#include <algorithm>
#include <cstring>
#include <vector>

#include "n3dstool/crypto.h"
#include "n3dstool/ncch.h"
#include "n3dstool/ncsd.h"

namespace n3d {

namespace {

void patch_ncch_ids(Bytes& ncch, uint64_t program_id, bool sign) {
  if (ncch.size() < sizeof(NcchHeader)) fail("NCCH content is too small");
  wr_le64(ncch.data() + 0x108, program_id);
  wr_le64(ncch.data() + 0x118, program_id);
  std::memset(ncch.data(), 0, 0x100);
  if (sign) {
    const auto digest = sha256(ncch.data() + 0x100, 0x100);
    rsa2048_sign(digest.data(), ncch.data());
  }
}

}  // namespace

Bytes build_cci(const std::vector<CciContentInput>& contents, uint64_t title_id,
                bool nomodtid, bool alignwr, bool sign) {
  if (contents.empty()) fail("CCI needs at least one content");
  constexpr uint32_t kBlock = 0x200;

  std::vector<Bytes> images;
  images.reserve(contents.size());
  for (const CciContentInput& content : contents) {
    images.push_back(read_file(content.path));
    if (images.back().size() < sizeof(NcchHeader))
      fail("content is too small to be an NCCH: " + content.path);
  }

  size_t base_index = 0;
  for (size_t i = 0; i < contents.size(); ++i) {
    if (contents[i].index == 0) {
      base_index = i;
      break;
    }
  }
  const uint64_t base_id = rd_le64(images[base_index].data() + 0x118);
  if (!nomodtid) {
    for (Bytes& image : images) patch_ncch_ids(image, base_id, sign);
  }

  uint64_t total = sizeof(NcsdHeader);
  for (const Bytes& image : images) total += align_up64(image.size(), kBlock);
  total = align_up64(total, kBlock);

  Bytes out(static_cast<size_t>(total), 0);
  auto* hdr = reinterpret_cast<NcsdHeader*>(out.data());
  hdr->magic = 0x4453434Eu;  // "NCSD"
  hdr->media_size = static_cast<uint32_t>(total / kBlock);
  hdr->title_id = title_id != 0 ? title_id : base_id;
  hdr->flags[3] = 0;
  hdr->flags[4] = 1;
  hdr->flags[5] = 1;
  hdr->flags[6] = 0;
  hdr->flags[7] = 0;

  uint64_t cursor = sizeof(NcsdHeader);
  for (size_t i = 0; i < images.size(); ++i) {
    const int index = contents[i].index;
    if (index < 0 || index > 7) fail("CCI content index must be 0-7");
    const uint64_t aligned = align_up64(images[i].size(), kBlock);
    hdr->partition_fs_type[index] = 1;
    hdr->partition_crypto_type[index] = 2;
    hdr->partitions[index].offset = static_cast<uint32_t>(cursor / kBlock);
    hdr->partitions[index].size = static_cast<uint32_t>(aligned / kBlock);
    hdr->partition_ids[index] = rd_le64(images[i].data() + 0x118);
    std::memcpy(out.data() + cursor, images[i].data(), images[i].size());
    cursor += aligned;
  }

  if (alignwr && !images.empty()) {
    // The Card2 writable region starts after the last NCCH; the zero padding
    // already present in the output keeps it aligned to the media unit.
  }

  if (sign) {
    const auto digest = sha256(out.data() + 0x100, 0x100);
    rsa2048_sign(digest.data(), out.data());
  }
  return out;
}

}  // namespace n3d
