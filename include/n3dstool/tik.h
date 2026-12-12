#pragma once

#include "n3dstool/common.h"

namespace n3d {

#pragma pack(push, 1)

struct TikSignature {
  be<uint32_t> sig_type;
  uint8_t data[0x100];
  uint8_t padding[0x3C];
};
static_assert(sizeof(TikSignature) == 0x140, "TikSignature must be 0x140 bytes");

struct TikHeader {
  uint8_t issuer[0x40];
  uint8_t ecc_pubkey[0x3C];
  uint8_t format_version;
  uint8_t ca_crl_version;
  uint8_t signer_crl_version;
  uint8_t encrypted_title_key[0x10];
  uint8_t padding0;
  uint8_t ticket_id[8];
  uint8_t device_id[4];
  uint8_t title_id[8];
  uint8_t padding1[2];
  uint8_t ticket_version[2];
  uint8_t padding2[8];
  uint8_t licence_type;
  uint8_t key_id;
  uint8_t property_mask[2];
  uint8_t custom_data[0x14];
  uint8_t padding3[0x14];
  uint8_t eshop_acc_id[4];
  uint8_t padding4;
  uint8_t audit;
  uint8_t padding5[0x42];
  uint8_t limits[0x40];
};
static_assert(sizeof(TikHeader) == 0x164, "TikHeader must be 0x164 bytes");

struct TikContentIndexHeader {
  be<uint32_t> fields[10];
};
static_assert(sizeof(TikContentIndexHeader) == 0x28,
              "TikContentIndexHeader must be 0x28 bytes");

struct TikContentIndex {
  be<uint32_t> level;
  uint8_t index[0x80];
};
static_assert(sizeof(TikContentIndex) == 0x84, "TikContentIndex must be 0x84 bytes");

#pragma pack(pop)

}  // namespace n3d
