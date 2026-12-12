#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "n3dstool/cia.h"
#include "n3dstool/common.h"
#include "n3dstool/exefs.h"
#include "n3dstool/firm.h"
#include "n3dstool/ncch.h"
#include "n3dstool/ncsd.h"
#include "n3dstool/romfs.h"
#include "n3dstool/tik.h"
#include "n3dstool/tmd.h"

namespace n3d {

enum class Format {
  Unknown,
  Ncsd,
  Ncch,
  Cia,
  Tmd,
  Tik,
  Firm,
  Exefs,
  Romfs,
};

std::string format_name(Format format);
Format parse_format(const std::string& name);
Format detect_format(const std::string& path, const std::string& hint);

struct InfoOptions {
  std::string input;
  std::string type;
  bool verbose = false;
  bool verify = false;
  bool dev = false;
  std::string title_key;
  std::string seeddb;
  std::string seed;
};

struct ExtractOptions : InfoOptions {
  std::string output;
  bool plain = false;
  bool raw = false;
  int ncch_index = -1;
  std::string footer;
};

struct VerifyOptions {
  std::string input;
  std::string type;
  bool verbose = false;
};

struct ExeFsFile {
  std::string name;
  uint64_t offset = 0;  // absolute offset in the source
  uint32_t size = 0;
  std::array<uint8_t, 32> hash{};
  bool hash_valid = false;
};

struct ExeFsView {
  std::shared_ptr<ByteSource> src;
  uint64_t base = 0;
  ExeFsHeader hdr{};
  std::vector<ExeFsFile> files;

  void load(const std::shared_ptr<ByteSource>& source, uint64_t offset, uint64_t size);
};

struct RomFsNode {
  std::string path;
  bool is_dir = false;
  uint64_t offset = 0;
  uint64_t size = 0;
};

struct RomFsView {
  std::shared_ptr<ByteSource> src;
  uint64_t base = 0;       // start of the RomFS header (after any IVFC layer)
  uint64_t size = 0;
  uint64_t ivfc_base = 0;  // start of the IVFC wrapper, if present
  bool ivfc = false;
  RomFsHeader hdr{};
  std::vector<RomFsNode> nodes;

  void load(const std::shared_ptr<ByteSource>& source, uint64_t offset, uint64_t size);
};

struct NcchView {
  std::shared_ptr<ByteSource> src;
  uint64_t base = 0;
  NcchHeader hdr{};
  bool valid = false;

  void load(const std::shared_ptr<ByteSource>& source, uint64_t offset);
  uint32_t block_size() const;
  uint64_t total_size() const;
  uint64_t exheader_offset() const;
  uint64_t exheader_size() const;
  uint64_t accessdesc_offset() const;
  uint64_t logo_offset() const;
  uint64_t logo_size() const;
  uint64_t plain_offset() const;
  uint64_t plain_size() const;
  uint64_t exefs_offset() const;
  uint64_t exefs_size() const;
  uint64_t romfs_offset() const;
  uint64_t romfs_size() const;
  bool has_exefs() const;
  bool has_romfs() const;
};

struct NcsdView {
  std::shared_ptr<ByteSource> src;
  uint64_t base = 0;
  NcsdHeader hdr{};
  uint32_t block_size = 0x200;
  std::vector<NcchView> partitions;  // indexed by partition number, may be sparse

  void load(const std::shared_ptr<ByteSource>& source, uint64_t offset);
};

struct CiaContent {
  uint16_t index = 0;
  uint32_t id = 0;
  uint64_t offset = 0;
  uint64_t size = 0;
};

struct CiaView {
  std::shared_ptr<ByteSource> src;
  uint64_t base = 0;
  CiaHeader hdr{};
  uint64_t cert_offset = 0;
  uint64_t tik_offset = 0;
  uint64_t tmd_offset = 0;
  uint64_t content_offset = 0;
  uint64_t meta_offset = 0;
  uint64_t footer_offset = 0;
  uint64_t footer_size = 0;
  std::vector<CiaContent> contents;

  void load(const std::shared_ptr<ByteSource>& source, uint64_t offset);
};

struct TmdView {
  std::shared_ptr<ByteSource> src;
  uint64_t base = 0;
  TmdSignature sig{};
  TmdHeader hdr{};
  std::vector<TmdContentInfo> info;
  std::vector<TmdContentChunk> chunks;
  uint64_t size = 0;

  void load(const std::shared_ptr<ByteSource>& source, uint64_t offset);
};

struct TikView {
  std::shared_ptr<ByteSource> src;
  uint64_t base = 0;
  TikSignature sig{};
  TikHeader hdr{};
  TikContentIndexHeader index_header{};
  std::vector<TikContentIndex> index;
  uint64_t size = 0;

  void load(const std::shared_ptr<ByteSource>& source, uint64_t offset);
};

struct FirmView {
  std::shared_ptr<ByteSource> src;
  uint64_t base = 0;
  FirmHeader hdr{};

  void load(const std::shared_ptr<ByteSource>& source, uint64_t offset);
};

bool verify_tmd(const TmdView& view);
bool verify_tik(const TikView& view);

void info_file(const InfoOptions& opts);
void extract_file(const ExtractOptions& opts);
int verify_file(const VerifyOptions& opts);

void print_ncsd_info(const NcsdView& view, bool verbose);
void print_ncch_info(const NcchView& view, bool verbose);
void print_exefs_info(const ExeFsView& view, bool verbose);
void print_romfs_info(const RomFsView& view, bool verbose);
void print_cia_info(const CiaView& view, bool verbose);
void print_tmd_info(const TmdView& view, bool verbose);
void print_tik_info(const TikView& view, bool verbose);
void print_firm_info(const FirmView& view, bool verbose);

int verify_ncch(const NcchView& view, bool verbose);
int verify_ncsd(const NcsdView& view, bool verbose);
int verify_exefs(const ExeFsView& view, bool verbose);
int verify_cia(const CiaView& view, bool verbose);
int verify_romfs_ivfc(const RomFsView& view, bool verbose);
int verify_firm(const FirmView& view, bool verbose);

void extract_ncsd(const NcsdView& view, const ExtractOptions& opts);
void extract_ncch(const NcchView& view, const ExtractOptions& opts);
void extract_exefs(const ExeFsView& view, const ExtractOptions& opts);
void extract_romfs(const RomFsView& view, const ExtractOptions& opts);
void extract_cia(const CiaView& view, const ExtractOptions& opts);
void extract_firm(const FirmView& view, const ExtractOptions& opts);

}  // namespace n3d
