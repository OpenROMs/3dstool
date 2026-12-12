#pragma once

#include "n3dstool/common.h"

namespace n3d {

#pragma pack(push, 1)

struct ExeFsFileEntry {
  uint8_t name[8];
  le<uint32_t> offset;  // relative to the end of the ExeFS header
  le<uint32_t> size;
};
static_assert(sizeof(ExeFsFileEntry) == 0x10, "ExeFsFileEntry must be 0x10 bytes");

struct ExeFsHeader {
  ExeFsFileEntry files[8];
  uint8_t reserved[0x80];
  uint8_t hashes[8][0x20];  // reverse order relative to files[]
};
static_assert(sizeof(ExeFsHeader) == 0x200, "ExeFsHeader must be 0x200 bytes");

#pragma pack(pop)

}  // namespace n3d
