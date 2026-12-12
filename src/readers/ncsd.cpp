#include "n3dstool/reader.h"

#include <cstdio>
#include <cstring>
#include <filesystem>

namespace n3d {

namespace fs = std::filesystem;

void NcsdView::load(const std::shared_ptr<ByteSource>& source, uint64_t offset) {
  src = source;
  base = offset;
  if (offset > src->size() || src->size() - offset < sizeof(NcsdHeader))
    fail("NCSD is too small");
  src->read(offset, &hdr, sizeof(hdr));
  if (std::memcmp(&hdr.magic, "NCSD", 4) != 0) fail("not an NCSD image");
  block_size = ncsd_block_size(hdr);
  partitions.assign(8, NcchView{});
  for (size_t i = 0; i < 8; ++i) {
    const uint32_t part_offset = hdr.partitions[i].offset;
    const uint32_t part_size = hdr.partitions[i].size;
    if (part_size == 0) continue;
    NcchView view;
    view.load(src, base + static_cast<uint64_t>(part_offset) * block_size);
    partitions[i] = view;
  }
}

void print_ncsd_info(const NcsdView& view, bool verbose) {
  const NcsdHeader& h = view.hdr;
  std::printf("NCSD\n");
  std::printf("  Media size:     0x%x media units (0x%llx bytes)\n", h.media_size.get(),
              static_cast<unsigned long long>(
                  static_cast<uint64_t>(h.media_size.get()) * view.block_size));
  std::printf("  Title ID:       0x%016llx\n",
              static_cast<unsigned long long>(h.title_id.get()));
  std::printf("  Block size:     0x%x\n", view.block_size);
  std::printf("  Partitions:\n");
  for (size_t i = 0; i < 8; ++i) {
    if (h.partitions[i].size == 0) continue;
    std::printf("    [%zu] fs=%u crypto=%u offset=0x%x size=0x%x\n", i,
                h.partition_fs_type[i], h.partition_crypto_type[i],
                h.partitions[i].offset.get(), h.partitions[i].size.get());
    const NcchView& part = view.partitions[i];
    if (part.valid) {
      std::printf("        NCCH program=0x%016llx size=0x%llx form=%u\n",
                  static_cast<unsigned long long>(part.hdr.program_id.get()),
                  static_cast<unsigned long long>(part.total_size()),
                  ncch_form_type(part.hdr));
      if (verbose) print_ncch_info(part, verbose);
    } else {
      std::printf("        (not an NCCH partition)\n");
    }
  }
}

int verify_ncsd(const NcsdView& view, bool verbose) {
  int failures = 0;
  for (size_t i = 0; i < view.partitions.size(); ++i) {
    if (!view.partitions[i].valid) continue;
    std::printf("Partition %zu:\n", i);
    failures += verify_ncch(view.partitions[i], verbose);
  }
  return failures == 0 ? 0 : 1;
}

void extract_ncsd(const NcsdView& view, const ExtractOptions& opts) {
  const fs::path out(opts.output);
  fs::create_directories(out);
  for (size_t i = 0; i < 8; ++i) {
    if (view.hdr.partitions[i].size == 0) continue;
    if (opts.ncch_index >= 0 && static_cast<int>(i) != opts.ncch_index) continue;
    const uint64_t part_offset =
        view.base + static_cast<uint64_t>(view.hdr.partitions[i].offset) * view.block_size;
    const uint64_t part_size =
        static_cast<uint64_t>(view.hdr.partitions[i].size) * view.block_size;
    const fs::path raw_path = out / ("partition" + std::to_string(i) + ".ncch");
    write_file(raw_path.string(), view.src->read(part_offset, static_cast<size_t>(part_size)));
    if (opts.raw) continue;
    const NcchView& part = view.partitions[i];
    if (part.valid) {
      ExtractOptions sub = opts;
      sub.output = (out / ("partition" + std::to_string(i))).string();
      extract_ncch(part, sub);
    } else {
      std::fprintf(stderr, "warning: partition %zu is not an NCCH; only the raw blob was written\n",
                   i);
    }
  }
}

}  // namespace n3d
