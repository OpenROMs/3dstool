#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "n3dstool/common.h"
#include "n3dstool/ncch.h"

namespace n3d {

struct ExeFsInput {
  std::string name;
  Bytes data;
};

Bytes build_exefs(const std::vector<ExeFsInput>& files, uint32_t block_size);

struct RomFsBuildResult {
  Bytes data;
  uint64_t header_size = 0;
  uint64_t total_size = 0;
};

RomFsBuildResult build_romfs_from_dir(const std::string& dir);

struct NcchBuildOptions {
  Bytes code;
  Bytes exheader;
  Bytes access_desc;
  Bytes logo;
  Bytes plain_region;
  Bytes romfs;
  Bytes banner;
  Bytes icon;
  bool cfa = false;
  bool exefs_logo = false;
  bool compress = false;
  bool sign = true;
  uint64_t program_id = 0;
  std::string maker_code = "00";
  std::string product_code = "CTR-P-3DST";
  uint8_t content_type = NcchContentApplication;
  uint16_t version = 0;
  uint32_t stack_size = 0x10000;
  uint64_t savedata_size = 0;
};

Bytes build_ncch(const NcchBuildOptions& opts);

struct CciContentInput {
  std::string path;
  int index = 0;
};

Bytes build_cci(const std::vector<CciContentInput>& contents, uint64_t title_id, bool nomodtid,
                bool alignwr, bool sign);

struct CiaContentInput {
  std::string path;
  int index = 0;
  uint32_t id = 0;
};

struct CiaBuildOptions {
  std::vector<CiaContentInput> contents;
  uint64_t title_id = 0;
  uint16_t title_version = 0;
  bool dlc = false;
  bool random_title_key = false;
  bool sign = true;
};

Bytes build_cia(const CiaBuildOptions& opts);

struct RsfSettings {
  bool valid = false;
  uint64_t title_id = 0;
  uint16_t title_version = 0;
  std::string maker_code = "00";
  std::string product_code = "CTR-P-CTAP";
  uint8_t content_type = NcchContentApplication;
  uint64_t savedata_size = 0;
  uint32_t stack_size = 0;
  bool use_on_sd = false;
};

RsfSettings parse_rsf(const std::string& path);

}  // namespace n3d
