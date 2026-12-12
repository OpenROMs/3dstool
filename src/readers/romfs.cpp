#include "n3dstool/reader.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <set>

#include "n3dstool/crypto.h"

namespace n3d {

namespace fs = std::filesystem;

namespace {

std::string join_path(const std::string& parent, const std::string& name) {
  if (parent.empty()) return name;
  if (name.empty()) return parent;
  return parent + "/" + name;
}

std::string safe_component(const std::string& name) {
  std::string out = name;
  for (char& c : out) {
    if (c == '/' || c == '\\' || c == '\0') c = '_';
  }
  if (out == "." || out == "..") out = "_" + out;
  return out;
}

}  // namespace

void RomFsView::load(const std::shared_ptr<ByteSource>& source, uint64_t offset,
                     uint64_t total) {
  src = source;
  ivfc_base = offset;
  base = offset;
  size = total;
  ivfc = false;

  if (total >= sizeof(IvfcHeader)) {
    IvfcHeader iv{};
    src->read(offset, &iv, sizeof(iv));
    if (std::memcmp(&iv.magic, "IVFC", 4) == 0) {
      const uint64_t master_off = align_up64(sizeof(IvfcHeader), 0x10);
      const uint64_t master_size = iv.master_hash_size;
      const uint64_t data_off =
          align_up64(master_off + master_size, 1ull << iv.levels[1].block_size_log2);
      const uint64_t data_size = iv.levels[2].hash_data_size;
      base = offset + data_off;
      size = data_size;
      ivfc = true;
    }
  }

  if (size < sizeof(RomFsHeader)) fail("RomFS is too small");
  src->read(base, &hdr, sizeof(hdr));
  if (hdr.header_size != sizeof(RomFsHeader)) fail("RomFS header size is invalid");

  const uint64_t dir_table = base + hdr.sections[1].offset;
  const uint64_t dir_size = hdr.sections[1].size;
  const uint64_t file_table = base + hdr.sections[3].offset;
  const uint64_t file_size = hdr.sections[3].size;
  if (dir_size < sizeof(RomFsDirEntry)) fail("RomFS directory table is too small");

  nodes.clear();
  std::set<uint32_t> visited_dirs;
  std::set<uint32_t> visited_files;

  std::function<void(uint32_t, const std::string&)> walk =
      [&](uint32_t dir_offset, const std::string& parent_path) {
        if (dir_offset == 0xFFFFFFFF || dir_offset >= dir_size) return;
        if (!visited_dirs.insert(dir_offset).second) return;

        RomFsDirEntry entry{};
        src->read(dir_table + dir_offset, &entry, sizeof(entry));
        if (entry.name_size > dir_size - dir_offset - sizeof(entry))
          fail("RomFS directory name is out of range");
        const Bytes name_bytes =
            src->read(dir_table + dir_offset + sizeof(entry), entry.name_size);
        const std::string name = utf16le_to_utf8(name_bytes.data(), name_bytes.size());
        const std::string path = join_path(parent_path, name);
        if (!name.empty()) nodes.push_back(RomFsNode{path, true, 0, 0});

        for (uint32_t file_offset = entry.file; file_offset != 0xFFFFFFFF;) {
          if (file_offset >= file_size) break;
          if (!visited_files.insert(file_offset).second) break;
          RomFsFileEntry file{};
          src->read(file_table + file_offset, &file, sizeof(file));
          if (file.name_size > file_size - file_offset - sizeof(file))
            fail("RomFS file name is out of range");
          const Bytes file_name_bytes =
              src->read(file_table + file_offset + sizeof(file), file.name_size);
          const std::string file_name =
              utf16le_to_utf8(file_name_bytes.data(), file_name_bytes.size());
          RomFsNode node;
          node.path = join_path(path, file_name);
          node.is_dir = false;
          node.offset = base + hdr.data_offset + file.data_offset;
          node.size = file.data_size;
          nodes.push_back(std::move(node));
          file_offset = file.sibling;
        }

        for (uint32_t child = entry.child; child != 0xFFFFFFFF;) {
          if (child >= dir_size || visited_dirs.count(child) != 0) break;
          RomFsDirEntry child_entry{};
          src->read(dir_table + child, &child_entry, sizeof(child_entry));
          const uint32_t sibling = child_entry.sibling;
          walk(child, path);
          child = sibling;
        }
      };

  walk(0, "");
}

void print_romfs_info(const RomFsView& view, bool verbose) {
  std::printf("RomFS%s\n", view.ivfc ? " (IVFC)" : "");
  std::printf("  Header size:  0x%08x\n", static_cast<uint32_t>(view.hdr.header_size));
  std::printf("  Dir hash:     0x%08x/0x%08x\n",
              static_cast<uint32_t>(view.hdr.sections[0].offset),
              static_cast<uint32_t>(view.hdr.sections[0].size));
  std::printf("  Dir table:    0x%08x/0x%08x\n",
              static_cast<uint32_t>(view.hdr.sections[1].offset),
              static_cast<uint32_t>(view.hdr.sections[1].size));
  std::printf("  File hash:    0x%08x/0x%08x\n",
              static_cast<uint32_t>(view.hdr.sections[2].offset),
              static_cast<uint32_t>(view.hdr.sections[2].size));
  std::printf("  File table:   0x%08x/0x%08x\n",
              static_cast<uint32_t>(view.hdr.sections[3].offset),
              static_cast<uint32_t>(view.hdr.sections[3].size));
  std::printf("  Data offset:  0x%08x\n", static_cast<uint32_t>(view.hdr.data_offset));
  std::printf("  Entries:      %zu\n", view.nodes.size());
  for (const RomFsNode& node : view.nodes) {
    if (node.is_dir) {
      std::printf("  %s/\n", node.path.c_str());
    } else {
      std::printf("  %-40s size=0x%llx\n", node.path.c_str(),
                  static_cast<unsigned long long>(node.size));
    }
    if (verbose && !node.is_dir) {
      std::printf("    offset=0x%llx\n", static_cast<unsigned long long>(node.offset));
    }
  }
}

int verify_romfs_ivfc(const RomFsView& view, bool verbose) {
  if (!view.ivfc) return 0;
  IvfcHeader iv{};
  view.src->read(view.ivfc_base, &iv, sizeof(iv));
  const uint64_t master_off = align_up64(sizeof(IvfcHeader), 0x10);
  const uint64_t master_size = iv.master_hash_size;
  const uint64_t data_off =
      align_up64(master_off + master_size, 1ull << iv.levels[1].block_size_log2);
  const uint64_t data_size = iv.levels[2].hash_data_size;
  const uint64_t hash0_off =
      align_up64(data_off + data_size, 1ull << iv.levels[0].block_size_log2);
  const uint64_t hash0_size = iv.levels[0].hash_data_size;
  const uint64_t hash1_off =
      align_up64(hash0_off + hash0_size, 1ull << iv.levels[1].block_size_log2);
  const uint64_t hash1_size = iv.levels[1].hash_data_size;

  int failures = 0;
  auto check_level = [&](uint64_t data_off_l, uint64_t data_size_l, uint64_t hash_off_l,
                         const char* label) {
    const uint64_t blocks = align_up64(data_size_l, 0x1000) / 0x1000;
    for (uint64_t j = 0; j < blocks; ++j) {
      Bytes block(0x1000, 0);
      const uint64_t available =
          data_size_l > j * 0x1000 ? std::min<uint64_t>(0x1000, data_size_l - j * 0x1000) : 0;
      if (available != 0) {
        const Bytes chunk = view.src->read(view.ivfc_base + data_off_l + j * 0x1000,
                                           static_cast<size_t>(available));
        std::memcpy(block.data(), chunk.data(), chunk.size());
      }
      const auto digest = sha256(block);
      Bytes stored = view.src->read(view.ivfc_base + hash_off_l + j * 0x20, 0x20);
      if (std::memcmp(digest.data(), stored.data(), 0x20) != 0) {
        if (verbose)
          std::printf("  [FAIL] IVFC %s block %llu\n", label,
                      static_cast<unsigned long long>(j));
        ++failures;
      }
    }
  };

  check_level(data_off, data_size, hash1_off, "data");
  check_level(hash1_off, hash1_size, hash0_off, "hash1");
  check_level(hash0_off, hash0_size, master_off, "hash0");
  if (verbose && failures == 0) std::printf("  [ OK ] IVFC hash tree\n");
  return failures == 0 ? 0 : 1;
}

void extract_romfs(const RomFsView& view, const ExtractOptions& opts) {
  const fs::path out(opts.output);
  fs::create_directories(out);
  for (const RomFsNode& node : view.nodes) {
    fs::path path = out;
    for (const std::string& part : [&]() {
           std::vector<std::string> parts;
           std::string current;
           for (char c : node.path) {
             if (c == '/') {
               if (!current.empty()) parts.push_back(current);
               current.clear();
             } else {
               current.push_back(c);
             }
           }
           if (!current.empty()) parts.push_back(current);
           return parts;
         }()) {
      path /= safe_component(part);
    }
    if (node.is_dir) {
      fs::create_directories(path);
    } else {
      // Empty files are written as empty files and do not stop the walk.
      const Bytes data = view.src->read(node.offset, static_cast<size_t>(node.size));
      write_file(path.string(), data);
    }
  }
}

}  // namespace n3d
