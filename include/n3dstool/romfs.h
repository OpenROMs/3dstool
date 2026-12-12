#pragma once

#include "n3dstool/common.h"

namespace n3d {

#pragma pack(push, 1)

struct RomFsSection {
  le<uint32_t> offset;
  le<uint32_t> size;
};

struct RomFsHeader {
  le<uint32_t> header_size;
  RomFsSection sections[4];
  le<uint32_t> data_offset;
};
static_assert(sizeof(RomFsHeader) == 0x28, "RomFsHeader must be 0x28 bytes");

struct RomFsDirEntry {
  le<uint32_t> parent;
  le<uint32_t> sibling;
  le<uint32_t> child;
  le<uint32_t> file;
  le<uint32_t> hash_sibling;
  le<uint32_t> name_size;
};
static_assert(sizeof(RomFsDirEntry) == 0x18, "RomFsDirEntry must be 0x18 bytes");

struct RomFsFileEntry {
  le<uint32_t> parent;
  le<uint32_t> sibling;
  le<uint64_t> data_offset;
  le<uint64_t> data_size;
  le<uint32_t> hash_sibling;
  le<uint32_t> name_size;
};
static_assert(sizeof(RomFsFileEntry) == 0x20, "RomFsFileEntry must be 0x20 bytes");

struct IvfcLevelEntry {
  le<uint64_t> logical_offset;
  le<uint64_t> hash_data_size;
  le<uint32_t> block_size_log2;
  uint8_t reserved[4];
};
static_assert(sizeof(IvfcLevelEntry) == 0x18, "IvfcLevelEntry must be 0x18 bytes");

struct IvfcHeader {
  le<uint32_t> magic;  // "IVFC"
  le<uint32_t> type_id;  // 0x10000 for CTR RomFS
  le<uint32_t> master_hash_size;
  IvfcLevelEntry levels[3];
  le<uint32_t> header_size;  // 0x5C
  uint8_t reserved[4];
};
static_assert(sizeof(IvfcHeader) == 0x5C, "IvfcHeader must be 0x5C bytes");

#pragma pack(pop)

}  // namespace n3d
