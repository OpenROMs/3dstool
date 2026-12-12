#pragma once

#include "n3dstool/common.h"

namespace n3d {

#pragma pack(push, 1)

struct NcsdPartition {
  le<uint32_t> offset;  // media units
  le<uint32_t> size;    // media units
};
static_assert(sizeof(NcsdPartition) == 8, "NcsdPartition must be 8 bytes");

struct NcsdHeader {
  uint8_t signature[0x100];
  le<uint32_t> magic;  // "NCSD"
  le<uint32_t> media_size;  // media units
  le<uint64_t> title_id;
  uint8_t partition_fs_type[8];
  uint8_t partition_crypto_type[8];
  NcsdPartition partitions[8];
  uint8_t reserved0[0x28];
  uint8_t flags[8];
  le<uint64_t> partition_ids[8];
  uint8_t reserved1[0x30];
};
static_assert(sizeof(NcsdHeader) == 0x200, "NcsdHeader must be 0x200 bytes");

#pragma pack(pop)

inline uint32_t ncsd_block_size(const NcsdHeader& h) { return 1u << (h.flags[6] + 9); }

}  // namespace n3d
