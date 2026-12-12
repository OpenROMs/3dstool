#include "n3dstool/writer.h"

#include <cstring>
#include <vector>

#include "n3dstool/cia.h"
#include "n3dstool/crypto.h"
#include "n3dstool/ncch.h"
#include "n3dstool/tik.h"
#include "n3dstool/tmd.h"

namespace n3d {

namespace {

uint32_t content_segments(const std::vector<CiaContentInput>& contents) {
  uint32_t level = 0;
  uint32_t segments = 0;
  for (const CiaContentInput& content : contents) {
    if (content.index >= static_cast<int>(level)) {
      level = static_cast<uint32_t>(((content.index + 0x3FF) / 0x400) * 0x400);
      ++segments;
    }
  }
  return segments;
}

}  // namespace

Bytes build_cia(const CiaBuildOptions& opts) {
  if (opts.contents.empty()) fail("CIA needs at least one content");

  std::vector<Bytes> images;
  images.reserve(opts.contents.size());
  for (const CiaContentInput& content : opts.contents) {
    images.push_back(read_file(content.path));
    if (images.back().size() < sizeof(NcchHeader))
      fail("content is too small to be an NCCH: " + content.path);
  }

  const uint64_t title_id =
      opts.title_id != 0 ? opts.title_id : rd_le64(images[0].data() + 0x118);
  const uint16_t count = static_cast<uint16_t>(images.size());

  uint64_t content_total = 0;
  std::vector<uint64_t> content_sizes;
  content_sizes.reserve(images.size());
  for (const Bytes& image : images) {
    const uint64_t aligned = align_up64(image.size(), 0x10);
    content_sizes.push_back(aligned);
    content_total += aligned;
  }

  // TMD
  const uint64_t tmd_size = sizeof(TmdSignature) + sizeof(TmdHeader) +
                            sizeof(TmdContentInfo) * 64 +
                            sizeof(TmdContentChunk) * count;
  Bytes tmd(static_cast<size_t>(tmd_size), 0);
  auto* tmd_sig = reinterpret_cast<TmdSignature*>(tmd.data());
  auto* tmd_hdr = reinterpret_cast<TmdHeader*>(tmd.data() + sizeof(TmdSignature));
  auto* tmd_info =
      reinterpret_cast<TmdContentInfo*>(tmd.data() + sizeof(TmdSignature) + sizeof(TmdHeader));
  auto* tmd_chunks = reinterpret_cast<TmdContentChunk*>(
      tmd.data() + sizeof(TmdSignature) + sizeof(TmdHeader) + sizeof(TmdContentInfo) * 64);

  tmd_sig->sig_type = 0x00010004;
  std::memcpy(tmd_hdr->issuer, "Root-CA00000003-CP0000000b", 26);
  tmd_hdr->format_version = 1;
  wr_be64(tmd_hdr->title_id, title_id);
  wr_be32(tmd_hdr->title_type, opts.dlc ? 0x80 : 0x40);
  tmd_hdr->title_version = opts.title_version;
  tmd_hdr->content_count = count;
  tmd_hdr->boot_content = 0;

  for (size_t i = 0; i < images.size(); ++i) {
    const CiaContentInput& content = opts.contents[i];
    tmd_chunks[i].id = content.id != 0 ? content.id : static_cast<uint32_t>(i);
    tmd_chunks[i].index = static_cast<uint16_t>(content.index);
    tmd_chunks[i].flags = 0;
    tmd_chunks[i].size = images[i].size();
    const auto digest = sha256(images[i]);
    std::memcpy(tmd_chunks[i].hash, digest.data(), digest.size());
  }
  tmd_info[0].index_offset = 0;
  tmd_info[0].command_count = count;
  const auto chunks_hash =
      sha256(tmd_chunks, sizeof(TmdContentChunk) * static_cast<size_t>(count));
  std::memcpy(tmd_info[0].hash, chunks_hash.data(), chunks_hash.size());
  const auto info_hash = sha256(tmd_info, sizeof(TmdContentInfo) * 64);
  std::memcpy(tmd_hdr->info_record_hash, info_hash.data(), info_hash.size());
  if (opts.sign) {
    const auto digest = sha256(tmd_hdr, sizeof(TmdHeader));
    rsa2048_sign(digest.data(), tmd_sig->data);
  }

  // Ticket
  const uint32_t segments = content_segments(opts.contents);
  const uint64_t tik_size = sizeof(TikSignature) + sizeof(TikHeader) +
                            sizeof(TikContentIndexHeader) +
                            sizeof(TikContentIndex) * segments;
  Bytes tik(static_cast<size_t>(tik_size), 0);
  auto* tik_sig = reinterpret_cast<TikSignature*>(tik.data());
  auto* tik_hdr = reinterpret_cast<TikHeader*>(tik.data() + sizeof(TikSignature));
  auto* index_hdr = reinterpret_cast<TikContentIndexHeader*>(
      tik.data() + sizeof(TikSignature) + sizeof(TikHeader));
  auto* index_data = reinterpret_cast<TikContentIndex*>(
      tik.data() + sizeof(TikSignature) + sizeof(TikHeader) + sizeof(TikContentIndexHeader));

  tik_sig->sig_type = 0x00010004;
  std::memcpy(tik_hdr->issuer, "Root-CA00000003-XS0000000c", 26);
  tik_hdr->format_version = 1;
  wr_be64(tik_hdr->title_id, title_id);
  if (opts.random_title_key) {
    random_bytes(tik_hdr->encrypted_title_key, sizeof(tik_hdr->encrypted_title_key));
  } else {
    std::memset(tik_hdr->encrypted_title_key, 0, sizeof(tik_hdr->encrypted_title_key));
  }

  index_hdr->fields[0] = 0x00010014;
  index_hdr->fields[1] = static_cast<uint32_t>(sizeof(TikContentIndexHeader) +
                                                sizeof(TikContentIndex) * segments);
  index_hdr->fields[2] = 0x00000014;
  index_hdr->fields[3] = 0x00010014;
  index_hdr->fields[4] = 0;
  index_hdr->fields[5] = sizeof(TikContentIndexHeader);
  index_hdr->fields[6] = segments;
  index_hdr->fields[7] = sizeof(TikContentIndex);
  index_hdr->fields[8] = static_cast<uint32_t>(sizeof(TikContentIndex) * segments);
  index_hdr->fields[9] = 0x00030000;

  for (const CiaContentInput& content : opts.contents) {
    const uint32_t index = static_cast<uint32_t>(content.index);
    const uint32_t segment = index / 0x400;
    index_data[segment].level = (index / 0x400) * 0x400;
    index_data[segment].index[(index & 0x3FF) / 8] |= static_cast<uint8_t>(1u << (index & 7));
  }
  if (opts.sign) {
    const auto digest = sha256(tik.data() + sizeof(TikSignature),
                               static_cast<size_t>(tik_size - sizeof(TikSignature)));
    rsa2048_sign(digest.data(), tik_sig->data);
  }

  // CIA container
  const uint64_t tik_offset = align_up64(sizeof(CiaHeader), 0x40);
  const uint64_t tmd_offset = align_up64(tik_offset + tik_size, 0x40);
  const uint64_t content_offset = align_up64(tmd_offset + tmd_size, 0x40);
  const uint64_t meta_offset = align_up64(content_offset + content_total, 0x40);
  const uint64_t total = meta_offset;
  Bytes out(static_cast<size_t>(total), 0);
  auto* hdr = reinterpret_cast<CiaHeader*>(out.data());
  hdr->header_size = sizeof(CiaHeader);
  hdr->type = 0;
  hdr->version = 0;
  hdr->cert_size = 0;
  hdr->tik_size = static_cast<uint32_t>(tik_size);
  hdr->tmd_size = static_cast<uint32_t>(tmd_size);
  hdr->meta_size = 0;
  hdr->content_size = content_total;
  for (const CiaContentInput& content : opts.contents) {
    const uint32_t index = static_cast<uint32_t>(content.index);
    if (index / 8 >= sizeof(hdr->content_index)) fail("CIA content index is too large");
    hdr->content_index[index / 8] |= static_cast<uint8_t>(0x80u >> (index & 7));
  }

  std::memcpy(out.data() + tik_offset, tik.data(), tik.size());
  std::memcpy(out.data() + tmd_offset, tmd.data(), tmd.size());
  uint64_t cursor = content_offset;
  for (size_t i = 0; i < images.size(); ++i) {
    std::memcpy(out.data() + cursor, images[i].data(), images[i].size());
    cursor += content_sizes[i];
  }
  return out;
}

}  // namespace n3d
