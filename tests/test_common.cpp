#include <cstdio>
#include <cstring>

#include "n3dstool/common.h"
#include "n3dstool/crypto.h"

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      std::fprintf(stderr, "check failed: %s\n", #cond);                  \
      return 1;                                                           \
    }                                                                     \
  } while (0)

int main() {
  using namespace n3d;

  uint8_t buffer[8] = {};
  wr_le32(buffer, 0x12345678);
  CHECK(buffer[0] == 0x78 && buffer[1] == 0x56 && buffer[2] == 0x34 && buffer[3] == 0x12);
  CHECK(rd_le32(buffer) == 0x12345678);
  wr_be32(buffer, 0x12345678);
  CHECK(buffer[0] == 0x12 && buffer[1] == 0x34 && buffer[2] == 0x56 && buffer[3] == 0x78);
  CHECK(rd_be32(buffer) == 0x12345678);

  wr_le16(buffer, 0xABCD);
  CHECK(buffer[0] == 0xCD && buffer[1] == 0xAB);
  CHECK(rd_le16(buffer) == 0xABCD);
  wr_be16(buffer, 0xABCD);
  CHECK(buffer[0] == 0xAB && buffer[1] == 0xCD);
  CHECK(rd_be16(buffer) == 0xABCD);

  wr_le64(buffer, 0x0102030405060708ull);
  CHECK(rd_le64(buffer) == 0x0102030405060708ull);
  wr_be64(buffer, 0x0102030405060708ull);
  CHECK(rd_be64(buffer) == 0x0102030405060708ull);

  CHECK(align_up(0x123, 0x10) == 0x130);
  CHECK(align_up(0x120, 0x10) == 0x120);
  CHECK(align_up64(0x1001, 0x1000) == 0x2000);

  wr_le32(buffer, 0xDEADBEEF);
  CHECK(to_hex(buffer, 4) == "efbeadde");
  const Bytes parsed = from_hex("00ff10");
  CHECK(parsed.size() == 3 && parsed[0] == 0x00 && parsed[1] == 0xFF && parsed[2] == 0x10);

  const Bytes utf16 = utf8_to_utf16le("A\xC3\xA9");
  CHECK(utf16.size() == 4);
  CHECK(rd_le16(utf16.data()) == 0x0041);
  CHECK(rd_le16(utf16.data() + 2) == 0x00E9);

  const auto digest = sha256("", 0);
  const uint8_t expected[32] = {
      0xE3, 0xB0, 0xC4, 0x42, 0x98, 0xFC, 0x1C, 0x14, 0x9A, 0xFB, 0xF4, 0xC8, 0x99, 0x6F, 0xB9,
      0x24, 0x27, 0xAE, 0x41, 0xE4, 0x64, 0x9B, 0x93, 0x4C, 0xA4, 0x95, 0x99, 0x1B, 0x78, 0x52,
      0xB8, 0x55};
  CHECK(std::memcmp(digest.data(), expected, sizeof(expected)) == 0);

  std::printf("common tests passed\n");
  return 0;
}
