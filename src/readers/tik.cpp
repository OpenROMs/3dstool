#include "n3dstool/reader.h"

#include <cstdio>
#include <cstring>

namespace n3d {

void TikView::load(const std::shared_ptr<ByteSource>& source, uint64_t offset) {
  src = source;
  base = offset;
  if (offset > src->size() || src->size() - offset < sizeof(TikSignature) + sizeof(TikHeader))
    fail("ticket is too small");
  src->read(offset, &sig, sizeof(sig));
  src->read(offset + sizeof(sig), &hdr, sizeof(hdr));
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
  }
}

}  // namespace n3d
