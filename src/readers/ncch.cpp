#include "n3dstool/reader.h"

#include <cstdio>
#include <cstring>
#include <filesystem>

#include "n3dstool/crypto.h"

namespace n3d {

namespace fs = std::filesystem;

namespace {

std::string fixed_string(const uint8_t* data, size_t len) {
  size_t n = 0;
  while (n < len && data[n] != 0) ++n;
  return std::string(reinterpret_cast<const char*>(data), n);
}

}  // namespace

void NcchView::load(const std::shared_ptr<ByteSource>& source, uint64_t offset) {
  src = source;
  base = offset;
  valid = false;
  if (offset > src->size() || src->size() - offset < sizeof(NcchHeader)) return;
  src->read(offset, &hdr, sizeof(hdr));
  valid = std::memcmp(&hdr.magic, "NCCH", 4) == 0;
}

uint32_t NcchView::block_size() const { return ncch_block_size(hdr); }
uint64_t NcchView::total_size() const { return static_cast<uint64_t>(hdr.content_size) * block_size(); }
uint64_t NcchView::exheader_offset() const { return base + sizeof(NcchHeader); }
uint64_t NcchView::exheader_size() const { return hdr.exheader_size; }
uint64_t NcchView::accessdesc_offset() const { return exheader_offset() + exheader_size(); }
uint64_t NcchView::logo_offset() const { return base + static_cast<uint64_t>(hdr.logo_offset) * block_size(); }
uint64_t NcchView::logo_size() const { return static_cast<uint64_t>(hdr.logo_size) * block_size(); }
uint64_t NcchView::plain_offset() const { return base + static_cast<uint64_t>(hdr.plain_offset) * block_size(); }
uint64_t NcchView::plain_size() const { return static_cast<uint64_t>(hdr.plain_size) * block_size(); }
uint64_t NcchView::exefs_offset() const { return base + static_cast<uint64_t>(hdr.exefs_offset) * block_size(); }
uint64_t NcchView::exefs_size() const { return static_cast<uint64_t>(hdr.exefs_size) * block_size(); }
uint64_t NcchView::romfs_offset() const { return base + static_cast<uint64_t>(hdr.romfs_offset) * block_size(); }
uint64_t NcchView::romfs_size() const { return static_cast<uint64_t>(hdr.romfs_size) * block_size(); }
bool NcchView::has_exefs() const { return exefs_size() != 0; }
bool NcchView::has_romfs() const { return romfs_size() != 0; }

void print_ncch_info(const NcchView& view, bool verbose) {
  const NcchHeader& h = view.hdr;
  const std::string product = fixed_string(h.product_code, sizeof(h.product_code));
  std::printf("NCCH\n");
  std::printf("  Content size:   0x%llx (0x%x media units)\n",
              static_cast<unsigned long long>(view.total_size()), h.content_size.get());
  std::printf("  Partition ID:   0x%016llx\n",
              static_cast<unsigned long long>(h.partition_id.get()));
  std::printf("  Program ID:     0x%016llx\n",
              static_cast<unsigned long long>(h.program_id.get()));
  std::printf("  Maker code:     %.2s\n", reinterpret_cast<const char*>(h.maker_code));
  std::printf("  Format version: %u\n", h.format_version.get());
  std::printf("  Product code:   %s\n", product.c_str());
  std::printf("  Form type:      %u\n", ncch_form_type(h));
  std::printf("  Content type:   %u\n", ncch_content_type(h));
  std::printf("  Encrypted:      %s\n", ncch_encrypted(h) ? "yes" : "no");
  std::printf("  Block size:     0x%x\n", view.block_size());
  std::printf("  ExHeader:       offset=0x%llx size=0x%llx\n",
              static_cast<unsigned long long>(view.exheader_offset()),
              static_cast<unsigned long long>(view.exheader_size()));
  std::printf("  Plain region:   offset=0x%llx size=0x%llx\n",
              static_cast<unsigned long long>(view.plain_offset()),
              static_cast<unsigned long long>(view.plain_size()));
  std::printf("  Logo:           offset=0x%llx size=0x%llx\n",
              static_cast<unsigned long long>(view.logo_offset()),
              static_cast<unsigned long long>(view.logo_size()));
  std::printf("  ExeFS:          offset=0x%llx size=0x%llx\n",
              static_cast<unsigned long long>(view.exefs_offset()),
              static_cast<unsigned long long>(view.exefs_size()));
  std::printf("  RomFS:          offset=0x%llx size=0x%llx\n",
              static_cast<unsigned long long>(view.romfs_offset()),
              static_cast<unsigned long long>(view.romfs_size()));

  if (verbose) {
    std::printf("  ExHeader hash:  %s\n", to_hex(h.exheader_hash, 0x20).c_str());
    std::printf("  Logo hash:      %s\n", to_hex(h.logo_hash, 0x20).c_str());
    std::printf("  ExeFS hash:     %s\n", to_hex(h.exefs_hash, 0x20).c_str());
    std::printf("  RomFS hash:     %s\n", to_hex(h.romfs_hash, 0x20).c_str());
  }

  if (view.exheader_size() >= sizeof(NcchExHeader)) {
    NcchExHeader ex{};
    view.src->read(view.exheader_offset(), &ex, sizeof(ex));
    const std::string name = fixed_string(ex.sci.name, sizeof(ex.sci.name));
    std::printf("  SCI name:       %s\n", name.c_str());
    std::printf("  Stack size:     0x%x\n", ex.sci.stack_size.get());
    std::printf("  Text size:      0x%x\n", ex.sci.text.code_size.get());
    std::printf("  Rodata size:    0x%x\n", ex.sci.rodata.code_size.get());
    std::printf("  Data size:      0x%x\n", ex.sci.data.code_size.get());
    std::printf("  BSS size:       0x%x\n", ex.sci.bss_size.get());
    std::printf("  SaveData size:  0x%llx\n",
                static_cast<unsigned long long>(ex.sci.savedata_size.get()));
  }

  if (view.has_exefs()) {
    ExeFsView exefs;
    exefs.load(view.src, view.exefs_offset(), view.exefs_size());
    print_exefs_info(exefs, verbose);
  }
  if (view.has_romfs()) {
    RomFsView romfs;
    romfs.load(view.src, view.romfs_offset(), view.romfs_size());
    print_romfs_info(romfs, verbose);
  }
}

int verify_ncch(const NcchView& view, bool verbose) {
  int failures = 0;
  auto check_hash = [&](const char* label, uint64_t offset, uint64_t size,
                        const uint8_t* expected) {
    if (size == 0) return;
    const Bytes data = view.src->read(offset, static_cast<size_t>(size));
    const auto digest = sha256(data);
    if (std::memcmp(digest.data(), expected, 0x20) != 0) {
      std::printf("  [FAIL] %s hash mismatch\n", label);
      ++failures;
    } else if (verbose) {
      std::printf("  [ OK ] %s hash\n", label);
    }
  };

  if (view.exheader_size() != 0) {
    check_hash("ExHeader", view.exheader_offset(), view.exheader_size(),
               view.hdr.exheader_hash);
  }
  if (view.logo_size() != 0) {
    check_hash("Logo", view.logo_offset(), view.logo_size(), view.hdr.logo_hash);
  }
  if (view.exefs_size() != 0) {
    const uint64_t hash_size =
        static_cast<uint64_t>(view.hdr.exefs_hash_size) * view.block_size();
    check_hash("ExeFS", view.exefs_offset(), hash_size, view.hdr.exefs_hash);
    ExeFsView exefs;
    exefs.load(view.src, view.exefs_offset(), view.exefs_size());
    failures += verify_exefs(exefs, verbose);
  }
  if (view.romfs_size() != 0) {
    const uint64_t hash_size =
        static_cast<uint64_t>(view.hdr.romfs_hash_size) * view.block_size();
    check_hash("RomFS", view.romfs_offset(), hash_size, view.hdr.romfs_hash);
    RomFsView romfs;
    romfs.load(view.src, view.romfs_offset(), view.romfs_size());
    failures += verify_romfs_ivfc(romfs, verbose);
  }

  Bytes header = view.src->read(view.base + 0x100, 0x100);
  const auto digest = sha256(header);
  if (signature_is_blank(view.hdr.signature)) {
    if (verbose) std::printf("  [SKIP] header signature is blank\n");
  } else if (rsa2048_verify(view.hdr.signature, digest.data())) {
    std::printf("  [ OK ] header signature (3dstool test key)\n");
  } else {
    std::printf("  [SKIP] header signature (unknown key)\n");
  }
  return failures == 0 ? 0 : 1;
}

void extract_ncch(const NcchView& view, const ExtractOptions& opts) {
  const fs::path out(opts.output);
  fs::create_directories(out);
  write_file((out / "header.bin").string(), view.src->read(view.base, 0x200));
  if (view.exheader_size() >= 0x400) {
    write_file((out / "exheader.bin").string(),
               view.src->read(view.exheader_offset(), 0x400));
  }
  if (view.exheader_size() >= 0x800) {
    write_file((out / "accessdesc.bin").string(),
               view.src->read(view.accessdesc_offset(), 0x400));
  }
  if (view.logo_size() != 0) {
    write_file((out / "logo.bin").string(),
               view.src->read(view.logo_offset(), static_cast<size_t>(view.logo_size())));
  }
  if (view.plain_size() != 0) {
    write_file((out / "plain.bin").string(),
               view.src->read(view.plain_offset(), static_cast<size_t>(view.plain_size())));
  }
  if (view.has_exefs()) {
    write_file((out / "exefs.bin").string(),
               view.src->read(view.exefs_offset(), static_cast<size_t>(view.exefs_size())));
  }
  if (view.has_romfs()) {
    write_file((out / "romfs.bin").string(),
               view.src->read(view.romfs_offset(), static_cast<size_t>(view.romfs_size())));
  }
  if (ncch_encrypted(view.hdr) && !opts.plain) {
    std::fprintf(stderr,
                 "warning: NCCH is encrypted; extracted regions are still encrypted "
                 "(no key schedule is available)\n");
  }
  if (opts.raw) return;
  if (view.has_exefs()) {
    ExeFsView exefs;
    exefs.load(view.src, view.exefs_offset(), view.exefs_size());
    ExtractOptions sub = opts;
    sub.output = (out / "exefs").string();
    extract_exefs(exefs, sub);
  }
  if (view.has_romfs()) {
    RomFsView romfs;
    romfs.load(view.src, view.romfs_offset(), view.romfs_size());
    ExtractOptions sub = opts;
    sub.output = (out / "romfs").string();
    extract_romfs(romfs, sub);
  }
}

}  // namespace n3d
