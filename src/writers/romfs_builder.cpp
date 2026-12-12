#include "n3dstool/writer.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <vector>

#include "n3dstool/romfs.h"

namespace n3d {

namespace fs = std::filesystem;

namespace {

struct Node {
  std::string name;
  Bytes name_utf16;
  Bytes data;
  std::vector<Node> files;
  std::vector<Node> dirs;
};

Node load_dir(const fs::path& path, const std::string& name) {
  Node node;
  node.name = name;
  node.name_utf16 = utf8_to_utf16le(name);

  std::vector<fs::directory_entry> entries;
  for (const fs::directory_entry& entry : fs::directory_iterator(path)) {
    entries.push_back(entry);
  }
  std::sort(entries.begin(), entries.end(),
            [](const fs::directory_entry& a, const fs::directory_entry& b) {
              return a.path().filename().string() < b.path().filename().string();
            });
  for (const fs::directory_entry& entry : entries) {
    const std::string child_name = entry.path().filename().string();
    if (entry.is_directory()) {
      node.dirs.push_back(load_dir(entry.path(), child_name));
    } else if (entry.is_regular_file()) {
      Node file;
      file.name = child_name;
      file.name_utf16 = utf8_to_utf16le(child_name);
      file.data = read_file(entry.path().string());
      node.files.push_back(std::move(file));
    }
  }
  return node;
}

uint32_t hash_table_count(uint32_t num) {
  uint32_t count = num;
  if (num < 3) {
    count = 3;
  } else if (count < 19) {
    count |= 1;
  } else {
    while (count % 2 == 0 || count % 3 == 0 || count % 5 == 0 || count % 7 == 0 ||
           count % 11 == 0 || count % 13 == 0 || count % 17 == 0) {
      ++count;
    }
  }
  return count;
}

uint32_t path_hash(uint32_t parent, const Bytes& name_utf16) {
  uint32_t hash = parent ^ 123456789u;
  for (size_t i = 0; i + 1 < name_utf16.size(); i += 2) {
    hash = (hash >> 5) | (hash << 27);
    hash ^= rd_le16(name_utf16.data() + i);
  }
  return hash;
}

struct Level {
  uint64_t offset = 0;
  uint64_t size = 0;
};

class Builder {
 public:
  void calc_dir_size(Node& node) {
    if (dir_table_len_ == 0) {
      dir_table_len_ = sizeof(RomFsDirEntry);
    } else {
      dir_table_len_ += sizeof(RomFsDirEntry) + align_up(name_size(node), 4);
    }
    for (const Node& file : node.files) {
      file_table_len_ += sizeof(RomFsFileEntry) + align_up(name_size(file), 4);
      if (!file.data.empty()) data_len_ = align_up64(data_len_, 0x10) + file.data.size();
      ++file_num_;
    }
    for (Node& dir : node.dirs) {
      calc_dir_size(dir);
      ++dir_num_;
    }
  }

  void add_dir(Node& node, uint32_t parent, uint32_t sibling) {
    const uint32_t offset = dir_table_len_;
    auto* entry = reinterpret_cast<RomFsDirEntry*>(dir_table_ + offset);
    entry->parent = parent;
    entry->sibling = sibling;
    entry->child = 0xFFFFFFFFu;
    entry->file = 0xFFFFFFFFu;
    entry->name_size = name_size(node);
    if (!node.name_utf16.empty()) {
      std::memcpy(dir_table_ + offset + sizeof(RomFsDirEntry), node.name_utf16.data(),
                  node.name_utf16.size());
    }
    const uint32_t hash_index = path_hash(parent, node.name_utf16) % dir_hash_count_;
    entry->hash_sibling = rd_le32(dir_hash_ + hash_index * 4);
    wr_le32(dir_hash_ + hash_index * 4, offset);
    dir_table_len_ += sizeof(RomFsDirEntry) + align_up(name_size(node), 4);
  }

  void add_file(Node& node, uint32_t parent, uint32_t sibling) {
    const uint32_t offset = file_table_len_;
    auto* entry = reinterpret_cast<RomFsFileEntry*>(file_table_ + offset);
    entry->parent = parent;
    entry->sibling = sibling;
    if (!node.data.empty()) {
      const uint64_t data_offset = align_up64(data_len_, 0x10);
      entry->data_offset = data_offset;
      entry->data_size = node.data.size();
      std::memcpy(data_ + data_offset, node.data.data(), node.data.size());
      data_len_ = data_offset + node.data.size();
    } else {
      entry->data_offset = 0;
      entry->data_size = 0;
    }
    entry->name_size = name_size(node);
    if (!node.name_utf16.empty()) {
      std::memcpy(file_table_ + offset + sizeof(RomFsFileEntry), node.name_utf16.data(),
                  node.name_utf16.size());
    }
    const uint32_t hash_index = path_hash(parent, node.name_utf16) % file_hash_count_;
    entry->hash_sibling = rd_le32(file_hash_ + hash_index * 4);
    wr_le32(file_hash_ + hash_index * 4, offset);
    file_table_len_ += sizeof(RomFsFileEntry) + align_up(name_size(node), 4);
  }

  void add_dir_children(Node& node, uint32_t dir_offset) {
    auto* entry = reinterpret_cast<RomFsDirEntry*>(dir_table_ + dir_offset);
    if (!node.files.empty()) {
      entry->file = file_table_len_;
      for (size_t i = 0; i < node.files.size(); ++i) {
        const uint32_t sibling =
            i + 1 < node.files.size()
                ? file_table_len_ + sizeof(RomFsFileEntry) + align_up(name_size(node.files[i]), 4)
                : 0xFFFFFFFFu;
        add_file(node.files[i], dir_offset, sibling);
      }
    }
    if (!node.dirs.empty()) {
      entry->child = dir_table_len_;
      std::vector<uint32_t> child_offsets;
      child_offsets.reserve(node.dirs.size());
      for (size_t i = 0; i < node.dirs.size(); ++i) {
        child_offsets.push_back(dir_table_len_);
        const uint32_t sibling =
            i + 1 < node.dirs.size()
                ? dir_table_len_ + sizeof(RomFsDirEntry) + align_up(name_size(node.dirs[i]), 4)
                : 0xFFFFFFFFu;
        add_dir(node.dirs[i], dir_offset, sibling);
      }
      for (size_t i = 0; i < node.dirs.size(); ++i) {
        add_dir_children(node.dirs[i], child_offsets[i]);
      }
    }
  }

  uint32_t dir_table_len_ = 0;
  uint32_t file_table_len_ = 0;
  uint64_t data_len_ = 0;
  uint32_t file_num_ = 0;
  uint32_t dir_num_ = 1;
  uint32_t dir_hash_count_ = 0;
  uint32_t file_hash_count_ = 0;
  uint8_t* dir_table_ = nullptr;
  uint8_t* file_table_ = nullptr;
  uint8_t* dir_hash_ = nullptr;
  uint8_t* file_hash_ = nullptr;
  uint8_t* data_ = nullptr;

 private:
  static uint32_t name_size(const Node& node) {
    return static_cast<uint32_t>(node.name_utf16.size());
  }
};

}  // namespace

RomFsBuildResult build_romfs_from_dir(const std::string& dir) {
  Builder builder;
  Node root = load_dir(fs::path(dir), "");
  builder.calc_dir_size(root);
  builder.dir_hash_count_ = hash_table_count(builder.dir_num_);
  builder.file_hash_count_ = hash_table_count(builder.file_num_);

  const uint32_t romfs_header_size =
      align_up(static_cast<uint32_t>(sizeof(RomFsHeader) + builder.dir_hash_count_ * 4 +
                                     builder.dir_table_len_ + builder.file_hash_count_ * 4 +
                                     builder.file_table_len_),
               0x10);

  Level level[4];
  level[3].size = romfs_header_size + builder.data_len_;
  level[2].size = align_up64(level[3].size, 0x1000) / 0x1000 * 0x20;
  level[1].size = align_up64(level[2].size, 0x1000) / 0x1000 * 0x20;
  level[0].size = align_up64(level[1].size, 0x1000) / 0x1000 * 0x20 + 0x60;

  level[0].offset = 0;
  level[3].offset = align_up64(level[0].size, 0x1000);
  level[1].offset = level[3].offset + align_up64(level[3].size, 0x1000);
  level[2].offset = level[1].offset + align_up64(level[1].size, 0x1000);
  const uint64_t total = level[2].offset + align_up64(level[2].size, 0x1000);

  Bytes out(static_cast<size_t>(total), 0);
  auto* header = reinterpret_cast<RomFsHeader*>(out.data() + level[3].offset);
  header->header_size = sizeof(RomFsHeader);
  uint32_t cursor = sizeof(RomFsHeader);
  header->sections[0].offset = cursor;
  header->sections[0].size = builder.dir_hash_count_ * 4;
  cursor += header->sections[0].size;
  header->sections[1].offset = cursor;
  header->sections[1].size = builder.dir_table_len_;
  cursor += header->sections[1].size;
  header->sections[2].offset = cursor;
  header->sections[2].size = builder.file_hash_count_ * 4;
  cursor += header->sections[2].size;
  header->sections[3].offset = cursor;
  header->sections[3].size = builder.file_table_len_;
  cursor += header->sections[3].size;
  header->data_offset = align_up(cursor, 0x10);

  uint8_t* const level3 = out.data() + level[3].offset;
  builder.dir_hash_ = level3 + header->sections[0].offset;
  builder.dir_table_ = level3 + header->sections[1].offset;
  builder.file_hash_ = level3 + header->sections[2].offset;
  builder.file_table_ = level3 + header->sections[3].offset;
  builder.data_ = level3 + header->data_offset;
  for (uint32_t i = 0; i < builder.dir_hash_count_; ++i) {
    wr_le32(builder.dir_hash_ + i * 4, 0xFFFFFFFFu);
  }
  for (uint32_t i = 0; i < builder.file_hash_count_; ++i) {
    wr_le32(builder.file_hash_ + i * 4, 0xFFFFFFFFu);
  }

  builder.dir_table_len_ = 0;
  builder.file_table_len_ = 0;
  builder.data_len_ = 0;
  builder.add_dir(root, 0, 0xFFFFFFFFu);
  builder.add_dir_children(root, 0);

  auto* ivfc = reinterpret_cast<IvfcHeader*>(out.data() + level[0].offset);
  ivfc->magic = 0x43465649u;  // "IVFC"
  ivfc->type_id = 0x10000;
  ivfc->master_hash_size =
      static_cast<uint32_t>(align_up64(level[1].size, 0x1000) / 0x1000 * 0x20);
  ivfc->levels[0].logical_offset = 0;
  ivfc->levels[0].hash_data_size = level[1].size;
  ivfc->levels[0].block_size_log2 = 12;
  ivfc->levels[1].logical_offset = align_up64(level[1].size, 0x1000);
  ivfc->levels[1].hash_data_size = level[2].size;
  ivfc->levels[1].block_size_log2 = 12;
  ivfc->levels[2].logical_offset = align_up64(level[2].size, 0x1000);
  ivfc->levels[2].hash_data_size = level[3].size;
  ivfc->levels[2].block_size_log2 = 12;
  ivfc->header_size = sizeof(IvfcHeader);

  for (int i = 2; i >= 0; --i) {
    const uint64_t blocks = align_up64(level[i + 1].size, 0x1000) / 0x1000;
    for (uint64_t j = 0; j < blocks; ++j) {
      const uint8_t* block = out.data() + level[i + 1].offset + j * 0x1000;
      uint8_t* hash_pos =
          out.data() + level[i].offset + (i == 0 ? 0x60 : 0) + j * 0x20;
      const auto digest = sha256(block, 0x1000);
      std::memcpy(hash_pos, digest.data(), digest.size());
    }
  }

  RomFsBuildResult result;
  result.data = std::move(out);
  result.header_size = level[0].size;
  result.total_size = total;
  return result;
}

}  // namespace n3d
