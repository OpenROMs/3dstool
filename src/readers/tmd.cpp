#include "n3dstool/reader.h"

#include <cstdio>
#include <cstring>

#include "n3dstool/crypto.h"

namespace n3d {

void TmdView::load(const std::shared_ptr<ByteSource>& source, uint64_t offset) {
  src = source;
  base = offset;
  if (offset > src->size() || src->size() - offset < sizeof(TmdSignature) + sizeof(TmdHeader))
    fail("TMD is too small");
  src->read(offset, &sig, sizeof(sig));
  src->read(offset + sizeof(sig), &hdr, sizeof(hdr));
  const uint16_t count = hdr.content_count.get();
  const uint64_t info_offset = offset + sizeof(sig) + sizeof(hdr);
  const uint64_t chunk_offset = info_offset + sizeof(TmdContentInfo) * 64;
  if (chunk_offset > src->size() ||
      static_cast<uint64_t>(count) * sizeof(TmdContentChunk) > src->size() - chunk_offset) {
    fail("TMD content table is out of range");
  }
  info.resize(64);
  src->read(info_offset, info.data(), sizeof(TmdContentInfo) * 64);
  chunks.resize(count);
  if (count != 0) src->read(chunk_offset, chunks.data(), sizeof(TmdContentChunk) * count);
  size = chunk_offset - offset + sizeof(TmdContentChunk) * count;
}

bool verify_tmd(const TmdView& view) {
  const auto digest = sha256(&view.hdr, sizeof(view.hdr));
  if (signature_is_blank(view.sig.data)) {
    std::printf("  [SKIP] TMD signature is blank\n");
    return true;
  }
  if (view.sig.sig_type.get() != 0x00010004) {
    std::printf("  [SKIP] TMD signature type 0x%08x\n", view.sig.sig_type.get());
    return true;
  }
  if (rsa2048_verify(view.sig.data, digest.data())) {
    std::printf("  [ OK ] TMD signature (3dstool test key)\n");
    return true;
  }
  std::printf("  [FAIL] TMD signature\n");
  return false;
}

void print_tmd_info(const TmdView& view, bool verbose) {
  const TmdHeader& h = view.hdr;
  std::printf("TMD\n");
  std::printf("  Issuer:         %.64s\n", reinterpret_cast<const char*>(h.issuer));
  std::printf("  Title ID:       0x%016llx\n",
              static_cast<unsigned long long>(rd_be64(h.title_id)));
  std::printf("  Title version:  0x%04x\n", h.title_version.get());
  std::printf("  Title type:     0x%08x\n", rd_be32(h.title_type));
  std::printf("  Content count:  %u\n", h.content_count.get());
  std::printf("  Boot content:   %u\n", h.boot_content.get());
  std::printf("  Info hash:      %s\n", to_hex(h.info_record_hash, 0x20).c_str());
  for (size_t i = 0; i < view.chunks.size(); ++i) {
    const TmdContentChunk& chunk = view.chunks[i];
    std::printf("  Content %zu: id=0x%08x index=%u flags=0x%04x size=0x%llx\n", i,
                chunk.id.get(), chunk.index.get(), chunk.flags.get(),
                static_cast<unsigned long long>(chunk.size.get()));
    if (verbose) std::printf("    sha256=%s\n", to_hex(chunk.hash, 0x20).c_str());
  }
}

}  // namespace n3d
