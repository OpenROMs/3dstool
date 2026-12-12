#pragma once

#include "n3dstool/common.h"

namespace n3d {

#pragma pack(push, 1)

struct TmdSignature {
  be<uint32_t> sig_type;
  uint8_t data[0x100];
  uint8_t padding[0x3C];
};
static_assert(sizeof(TmdSignature) == 0x140, "TmdSignature must be 0x140 bytes");

struct TmdHeader {
  uint8_t issuer[0x40];
  uint8_t format_version;
  uint8_t ca_crl_version;
  uint8_t signer_crl_version;
  uint8_t padding0;
  uint8_t system_version[8];
  uint8_t title_id[8];  // big-endian
  uint8_t title_type[4];
  uint8_t group_id[2];
  uint8_t savedata_size[4];  // little-endian
  uint8_t priv_savedata_size[4];
  uint8_t padding1[4];
  uint8_t twl_flag;
  uint8_t padding2[0x31];
  uint8_t access_rights[4];
  be<uint16_t> title_version;
  be<uint16_t> content_count;
  be<uint16_t> boot_content;
  uint8_t padding3[2];
  uint8_t info_record_hash[0x20];
};
static_assert(sizeof(TmdHeader) == 0xC4, "TmdHeader must be 0xC4 bytes");

struct TmdContentInfo {
  be<uint16_t> index_offset;
  be<uint16_t> command_count;
  uint8_t hash[0x20];
};
static_assert(sizeof(TmdContentInfo) == 0x24, "TmdContentInfo must be 0x24 bytes");

struct TmdContentChunk {
  be<uint32_t> id;
  be<uint16_t> index;
  be<uint16_t> flags;
  be<uint64_t> size;
  uint8_t hash[0x20];
};
static_assert(sizeof(TmdContentChunk) == 0x30, "TmdContentChunk must be 0x30 bytes");

#pragma pack(pop)

}  // namespace n3d
