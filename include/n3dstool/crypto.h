#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "n3dstool/common.h"

namespace n3d {

// AES-128-CTR as used by 3DS NCCH regions (big-endian counter).
void aes128_ctr(const uint8_t key[16], const uint8_t counter[16], const void* input,
                void* output, size_t len);

// AES-128-CBC (used for title key encryption).
void aes128_cbc(const uint8_t key[16], const uint8_t iv[16], const void* input, void* output,
                size_t len, bool encrypt);

// RSA-2048 PKCS#1 v1.5 with SHA-256. The test key embedded in crypto.cpp is
// used for both signing and verification. Returns false for zero/0xFF
// signatures and for signatures made with any other key.
bool rsa2048_verify(const uint8_t signature[256], const uint8_t hash[32]);
bool rsa2048_sign(const uint8_t hash[32], uint8_t signature[256]);

// True when the signature block is all 0x00 or all 0xFF.
bool signature_is_blank(const uint8_t signature[256]);

void random_bytes(void* output, size_t len);

}  // namespace n3d
