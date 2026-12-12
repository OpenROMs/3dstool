#include "n3dstool/reader.h"

#include <cstring>

namespace n3d {

std::string format_name(Format format) {
  switch (format) {
    case Format::Ncsd: return "ncsd";
    case Format::Ncch: return "ncch";
    case Format::Cia: return "cia";
    case Format::Tmd: return "tmd";
    case Format::Tik: return "tik";
    case Format::Firm: return "firm";
    case Format::Exefs: return "exefs";
    case Format::Romfs: return "romfs";
    default: return "unknown";
  }
}

Format parse_format(const std::string& name) {
  if (name.empty() || name == "auto") return Format::Unknown;
  if (name == "ncsd" || name == "cci" || name == "3ds" || name == "csu") return Format::Ncsd;
  if (name == "ncch" || name == "cxi" || name == "cfa" || name == "cip") return Format::Ncch;
  if (name == "cia") return Format::Cia;
  if (name == "tmd") return Format::Tmd;
  if (name == "tik") return Format::Tik;
  if (name == "firm") return Format::Firm;
  if (name == "exefs") return Format::Exefs;
  if (name == "romfs") return Format::Romfs;
  fail("unknown input type '" + name + "'");
}

Format detect_format(const std::string& path, const std::string& hint) {
  const Format hinted = parse_format(hint);
  if (hinted != Format::Unknown) return hinted;

  FileSource source(path);
  const uint64_t size = source.size();
  const uint64_t head_size = std::min<uint64_t>(size, 0x2020);
  const Bytes head = source.read(0, static_cast<size_t>(head_size));

  if (head.size() >= 0x104) {
    if (std::memcmp(head.data() + 0x100, "NCCH", 4) == 0) return Format::Ncch;
    if (std::memcmp(head.data() + 0x100, "NCSD", 4) == 0) return Format::Ncsd;
  }
  if (head.size() >= 4) {
    if (std::memcmp(head.data(), "FIRM", 4) == 0) return Format::Firm;
    if (std::memcmp(head.data(), "IVFC", 4) == 0) return Format::Romfs;
  }
  if (head.size() >= 0x2020 && rd_le32(head.data()) == 0x2020 &&
      rd_le16(head.data() + 4) == 0) {
    return Format::Cia;
  }
  if (head.size() >= 0x200) {
    // ExeFS: first entry has a printable name, offset 0 and a plausible size.
    const uint32_t first_size = rd_le32(head.data() + 0x0C);
    const uint32_t first_offset = rd_le32(head.data() + 0x08);
    bool printable = true;
    for (int i = 0; i < 8; ++i) {
      const uint8_t c = head[static_cast<size_t>(i)];
      if (c == 0) break;
      if (c < 0x20 || c > 0x7E) printable = false;
    }
    if (printable && first_offset == 0 && first_size != 0 &&
        first_size <= size - 0x200) {
      return Format::Exefs;
    }
    // Bare RomFS: header size 0x28 and the data offset follows the file table.
    if (rd_le32(head.data()) == 0x28) {
      const uint32_t file_off = rd_le32(head.data() + 0x1C);
      const uint32_t file_len = rd_le32(head.data() + 0x20);
      const uint32_t data_off = rd_le32(head.data() + 0x24);
      if (data_off == align_up(file_off + file_len, 0x10) && data_off <= size) {
        return Format::Romfs;
      }
    }
  }
  if (head.size() >= 0x180) {
    const char* issuer = reinterpret_cast<const char*>(head.data() + 0x140);
    if (std::strncmp(issuer, "Root-", 5) == 0) {
      if (std::strstr(issuer, "-CP") != nullptr) return Format::Tmd;
      if (std::strstr(issuer, "-XS") != nullptr) return Format::Tik;
    }
  }
  return Format::Unknown;
}

}  // namespace n3d
