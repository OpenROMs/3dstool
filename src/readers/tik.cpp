#include "n3dstool/reader.h"

#include <cstdio>
#include <cstring>

#include "n3dstool/crypto.h"

namespace n3d {

void TikView::load(const std::shared_ptr<ByteSource>& source, uint64_t offset) {
  src = source;
  base = offset;
  const uint64_t header_end = sizeof(TikSignature) + sizeof(TikHeader) + sizeof(TikContentIndexHeader);
  if (offset > src->size() || src->size() - offset < header_end)
    fail("ticket is too small");
  src->read(offset, &sig, sizeof(sig));
  src->read(offset + sizeof(sig), &hdr, sizeof(hdr));
  src->read(offset + sizeof(sig) + sizeof(hdr), &index_header, sizeof(index_header));
  const uint32_t count = index_header.fields[6].get();
  const uint64_t index_offset = offset + header_end;
  if (count > (src->size() - index_offset) / sizeof(TikContentIndex))
    fail("ticket content index is out of range");
  index.resize(count);
  if (count != 0) src->read(index_offset, index.data(), sizeof(TikContentIndex) * count);
  size = header_end + sizeof(TikContentIndex) * count;
}

bool verify_tik(const TikView& view) {
  if (view.size <= sizeof(TikSignature)) return true;
  const Bytes body = view.src->read(view.base + sizeof(TikSignature),
                                    static_cast<size_t>(view.size - sizeof(TikSignature)));
  const auto digest = sha256(body);
  if (signature_is_blank(view.sig.data)) {
    std::printf("  [SKIP] ticket signature is blank\n");
    return true;
  }
  if (view.sig.sig_type.get() != 0x00010004) {
    std::printf("  [SKIP] ticket signature type 0x%08x\n", view.sig.sig_type.get());
    return true;
  }
  if (rsa2048_verify(view.sig.data, digest.data())) {
    std::printf("  [ OK ] ticket signature (3dstool test key)\n");
    return true;
  }
  std::printf("  [FAIL] ticket signature\n");
  return false;
}

void print_tik_info(const TikView& view, bool verbose) {
  const TikHeader& h = view.hdr;
  std::printf("Ticket\n");
  std::printf("  Issuer:         %.64s\n", reinterpret_cast<const char*>(h.issuer));
  std::printf("  Title ID:       0x%016llx\n",
              static_cast<unsigned long long>(rd_be64(h.title_id)));
  std::printf("  Ticket version: %u\n", rd_be16(h.ticket_version));
  std::printf("  Title key:      %s\n", to_hex(h.encrypted_title_key, 0x10).c_str());
  if (verbose) {
    std::printf("  Ticket ID:      %s\n", to_hex(h.ticket_id, 8).c_str());
    std::printf("  Device ID:      %s\n", to_hex(h.device_id, 4).c_str());
    std::printf("  Key ID:         %u\n", h.key_id);
    std::printf("  Licence type:   %u\n", h.licence_type);
    std::printf("  Content index:  %u\n", view.index_header.fields[6].get());
  }
}

}  // namespace n3d
