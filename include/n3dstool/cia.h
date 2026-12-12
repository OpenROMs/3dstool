#pragma once

#include "n3dstool/common.h"

namespace n3d {

#pragma pack(push, 1)

struct CiaHeader {
  le<uint32_t> header_size;  // 0x2020
  le<uint16_t> type;         // 0
  le<uint16_t> version;      // 0
  le<uint32_t> cert_size;
  le<uint32_t> tik_size;
  le<uint32_t> tmd_size;
  le<uint32_t> meta_size;
  le<uint64_t> content_size;
  uint8_t content_index[0x2000];
};
static_assert(sizeof(CiaHeader) == 0x2020, "CiaHeader must be 0x2020 bytes");

struct CiaMeta {
  le<uint64_t> dependencies[0x30];
  uint8_t padding0[0x180];
  le<uint32_t> core_version;
  uint8_t padding1[0xFC];
};
static_assert(sizeof(CiaMeta) == 0x400, "CiaMeta must be 0x400 bytes");

#pragma pack(pop)

}  // namespace n3d
