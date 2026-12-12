#include "n3dstool/writer.h"

#include <cstring>
#include <vector>

#include "n3dstool/crypto.h"
#include "n3dstool/exefs.h"
#include "n3dstool/ncch.h"
#include "n3dstool/romfs.h"

namespace n3d {

namespace {

uint64_t romfs_header_size(const Bytes& romfs) {
  if (romfs.size() >= sizeof(IvfcHeader)) {
    IvfcHeader ivfc{};
    std::memcpy(&ivfc, romfs.data(), sizeof(ivfc));
    if (std::memcmp(&ivfc.magic, "IVFC", 4) == 0) {
      return 0x60 + ivfc.master_hash_size.get();
    }
  }
  return sizeof(RomFsHeader);
}

}  // namespace

Bytes build_ncch(const NcchBuildOptions& opts) {
  constexpr uint32_t kBlock = 0x200;

  Bytes exheader;
  Bytes access_desc;
  Bytes exefs;
  if (!opts.cfa) {
    if (opts.exheader.size() >= 0x400) {
      exheader.assign(opts.exheader.begin(), opts.exheader.begin() + 0x400);
      if (opts.exheader.size() >= 0x800) {
        access_desc.assign(opts.exheader.begin() + 0x400, opts.exheader.begin() + 0x800);
      }
    } else {
      NcchExHeader generated{};
      std::memcpy(generated.sci.name, "3dstool", 7);
      generated.sci.stack_size = opts.stack_size;
      generated.sci.savedata_size = opts.savedata_size;
      exheader.assign(reinterpret_cast<const uint8_t*>(&generated),
                      reinterpret_cast<const uint8_t*>(&generated) + sizeof(generated));
    }
    if (!opts.access_desc.empty()) {
      access_desc = opts.access_desc;
    }
    access_desc.resize(0x400, 0);

    std::vector<ExeFsInput> files;
    if (!opts.code.empty()) files.push_back({".code", opts.code});
    if (!opts.banner.empty()) files.push_back({"banner", opts.banner});
    if (!opts.icon.empty()) files.push_back({"icon", opts.icon});
    if (opts.exefs_logo && !opts.logo.empty()) files.push_back({"logo", opts.logo});
    if (!files.empty()) exefs = build_exefs(files, kBlock);
  }

  uint64_t ncch_size = sizeof(NcchHeader);
  uint64_t exheader_offset = 0;
  uint64_t exheader_size = 0;
  uint64_t access_offset = 0;
  uint64_t access_size = 0;
  uint64_t logo_offset = 0;
  uint64_t logo_size = 0;
  uint64_t plain_offset = 0;
  uint64_t plain_size = 0;
  uint64_t exefs_offset = 0;
  uint64_t exefs_size = 0;
  uint64_t exefs_hash_size = 0;
  uint64_t romfs_offset = 0;
  uint64_t romfs_size = 0;
  uint64_t romfs_hash_size = 0;

  if (!exheader.empty()) {
    exheader_offset = ncch_size;
    exheader_size = exheader.size();
    ncch_size += exheader_size;
  }
  if (!access_desc.empty()) {
    access_offset = ncch_size;
    access_size = access_desc.size();
    ncch_size += access_size;
  }
  if (!opts.logo.empty() && !opts.exefs_logo) {
    logo_offset = align_up64(ncch_size, kBlock);
    logo_size = align_up64(opts.logo.size(), kBlock);
    ncch_size = logo_offset + logo_size;
  }
  if (!opts.plain_region.empty()) {
    plain_offset = align_up64(ncch_size, kBlock);
    plain_size = align_up64(opts.plain_region.size(), kBlock);
    ncch_size = plain_offset + plain_size;
  }
  if (!exefs.empty()) {
    exefs_hash_size = align_up64(sizeof(ExeFsHeader), kBlock);
    exefs_size = align_up64(exefs.size(), kBlock);
    exefs_offset = align_up64(ncch_size, kBlock);
    ncch_size = exefs_offset + exefs_size;
  }
  if (!opts.romfs.empty()) {
    romfs_hash_size = align_up64(romfs_header_size(opts.romfs), kBlock);
    romfs_size = align_up64(opts.romfs.size(), kBlock);
    romfs_offset = align_up64(ncch_size, 0x1000);
    ncch_size = romfs_offset + romfs_size;
  }
  ncch_size = align_up64(ncch_size, kBlock);

  Bytes out(static_cast<size_t>(ncch_size), 0);
  auto* hdr = reinterpret_cast<NcchHeader*>(out.data());
  hdr->magic = 0x4843434Eu;  // "NCCH"
  hdr->content_size = static_cast<uint32_t>(ncch_size / kBlock);
  hdr->partition_id = opts.program_id;
  hdr->program_id = opts.program_id;
  std::memcpy(hdr->maker_code, opts.maker_code.data(),
              std::min<size_t>(2, opts.maker_code.size()));
  hdr->format_version = opts.cfa ? 0 : 2;
  std::memcpy(hdr->product_code, opts.product_code.data(),
              std::min<size_t>(16, opts.product_code.size()));
  hdr->flags[3] = 0;
  hdr->flags[4] = 1;
  hdr->flags[5] = static_cast<uint8_t>(
      (opts.cfa ? NcchFormSimpleContent
                : (opts.romfs.empty() ? NcchFormExecutableWithoutRomfs : NcchFormExecutable)) |
      (opts.content_type << 2));
  hdr->flags[6] = 0;
  hdr->flags[7] = static_cast<uint8_t>(0x05 | (opts.romfs.empty() ? 0x02 : 0x00));
  hdr->exheader_size = static_cast<uint32_t>(exheader_size);
  hdr->plain_offset = static_cast<uint32_t>(plain_offset / kBlock);
  hdr->plain_size = static_cast<uint32_t>(plain_size / kBlock);
  hdr->logo_offset = static_cast<uint32_t>(logo_offset / kBlock);
  hdr->logo_size = static_cast<uint32_t>(logo_size / kBlock);
  hdr->exefs_offset = static_cast<uint32_t>(exefs_offset / kBlock);
  hdr->exefs_size = static_cast<uint32_t>(exefs_size / kBlock);
  hdr->exefs_hash_size = static_cast<uint32_t>(exefs_hash_size / kBlock);
  hdr->romfs_offset = static_cast<uint32_t>(romfs_offset / kBlock);
  hdr->romfs_size = static_cast<uint32_t>(romfs_size / kBlock);
  hdr->romfs_hash_size = static_cast<uint32_t>(romfs_hash_size / kBlock);

  if (!exheader.empty()) {
    std::memcpy(out.data() + exheader_offset, exheader.data(), exheader.size());
    const auto digest = sha256(exheader);
    std::memcpy(hdr->exheader_hash, digest.data(), digest.size());
  }
  if (!access_desc.empty()) {
    std::memcpy(out.data() + access_offset, access_desc.data(), access_desc.size());
  }
  if (!opts.logo.empty() && !opts.exefs_logo) {
    std::memcpy(out.data() + logo_offset, opts.logo.data(), opts.logo.size());
    const auto digest = sha256(out.data() + logo_offset, static_cast<size_t>(logo_size));
    std::memcpy(hdr->logo_hash, digest.data(), digest.size());
  }
  if (!opts.plain_region.empty()) {
    std::memcpy(out.data() + plain_offset, opts.plain_region.data(), opts.plain_region.size());
  }
  if (!exefs.empty()) {
    std::memcpy(out.data() + exefs_offset, exefs.data(), exefs.size());
    const auto digest = sha256(out.data() + exefs_offset, static_cast<size_t>(exefs_hash_size));
    std::memcpy(hdr->exefs_hash, digest.data(), digest.size());
  }
  if (!opts.romfs.empty()) {
    std::memcpy(out.data() + romfs_offset, opts.romfs.data(), opts.romfs.size());
    const auto digest = sha256(out.data() + romfs_offset, static_cast<size_t>(romfs_hash_size));
    std::memcpy(hdr->romfs_hash, digest.data(), digest.size());
  }

  if (opts.sign) {
    const auto digest = sha256(out.data() + 0x100, 0x100);
    rsa2048_sign(digest.data(), hdr->signature);
  }
  return out;
}

}  // namespace n3d
