#pragma once

#include "n3dstool/common.h"

namespace n3d {

#pragma pack(push, 1)

struct NcchHeader {
  uint8_t signature[0x100];
  le<uint32_t> magic;  // "NCCH"
  le<uint32_t> content_size;  // in media units
  le<uint64_t> partition_id;
  uint8_t maker_code[2];
  le<uint16_t> format_version;
  uint8_t seed_hash[4];
  le<uint64_t> program_id;
  uint8_t reserved0[0x10];
  uint8_t logo_hash[0x20];
  uint8_t product_code[0x10];
  uint8_t exheader_hash[0x20];
  le<uint32_t> exheader_size;  // bytes (0x400 or 0x800)
  uint8_t reserved1[4];
  uint8_t flags[8];
  le<uint32_t> plain_offset;
  le<uint32_t> plain_size;
  le<uint32_t> logo_offset;
  le<uint32_t> logo_size;
  le<uint32_t> exefs_offset;
  le<uint32_t> exefs_size;
  le<uint32_t> exefs_hash_size;
  uint8_t reserved2[4];
  le<uint32_t> romfs_offset;
  le<uint32_t> romfs_size;
  le<uint32_t> romfs_hash_size;
  uint8_t reserved3[4];
  uint8_t exefs_hash[0x20];
  uint8_t romfs_hash[0x20];
};
static_assert(sizeof(NcchHeader) == 0x200, "NcchHeader must be 0x200 bytes");

struct NcchCodeSegment {
  le<uint32_t> address;
  le<uint32_t> num_max_pages;
  le<uint32_t> code_size;
};
static_assert(sizeof(NcchCodeSegment) == 0xC, "NcchCodeSegment must be 0xC bytes");

struct NcchSystemControlInfo {
  uint8_t name[8];
  uint8_t padding0[5];
  uint8_t flags;
  le<uint16_t> remaster_version;
  NcchCodeSegment text;
  le<uint32_t> stack_size;
  NcchCodeSegment rodata;
  uint8_t padding1[4];
  NcchCodeSegment data;
  le<uint32_t> bss_size;
  le<uint64_t> dependency_list[0x30];
  le<uint64_t> savedata_size;
  le<uint64_t> jump_id;
  uint8_t padding2[0x30];
};
static_assert(sizeof(NcchSystemControlInfo) == 0x200,
              "NcchSystemControlInfo must be 0x200 bytes");

struct NcchExHeader {
  NcchSystemControlInfo sci;
  uint8_t access_control[0x200];
};
static_assert(sizeof(NcchExHeader) == 0x400, "NcchExHeader must be 0x400 bytes");

#pragma pack(pop)

enum : uint8_t {
  NcchFormUnassigned = 0,
  NcchFormSimpleContent = 1,
  NcchFormExecutableWithoutRomfs = 2,
  NcchFormExecutable = 3,
};

enum : uint8_t {
  NcchContentApplication = 0,
  NcchContentSystemUpdate = 1,
  NcchContentManual = 2,
  NcchContentChild = 3,
  NcchContentTrial = 4,
  NcchContentExtendedSystemUpdate = 5,
};

inline uint32_t ncch_block_size(const NcchHeader& h) { return 1u << (h.flags[6] + 9); }
inline uint8_t ncch_form_type(const NcchHeader& h) { return h.flags[5] & 0x3; }
inline uint8_t ncch_content_type(const NcchHeader& h) { return h.flags[5] >> 2; }
inline bool ncch_encrypted(const NcchHeader& h) { return (h.flags[7] & 0x04) == 0; }

}  // namespace n3d
