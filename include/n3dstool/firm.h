#pragma once

#include "n3dstool/common.h"

namespace n3d {

#pragma pack(push, 1)

struct FirmSection {
  le<uint32_t> offset;
  le<uint32_t> address;
  le<uint32_t> size;
  le<uint32_t> copy_method;
  uint8_t hash[0x20];
};
static_assert(sizeof(FirmSection) == 0x30, "FirmSection must be 0x30 bytes");

struct FirmHeader {
  le<uint32_t> magic;  // "FIRM"
  le<uint32_t> priority;
  le<uint32_t> entry_arm11;
  le<uint32_t> entry_arm9;
  uint8_t reserved[0x30];
  FirmSection sections[4];
  uint8_t signature[0x100];
};
static_assert(sizeof(FirmHeader) == 0x200, "FirmHeader must be 0x200 bytes");

#pragma pack(pop)

}  // namespace n3d
