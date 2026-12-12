#include "n3dstool/reader.h"

#include <cstdio>
#include <cstring>
#include <filesystem>

#include "n3dstool/crypto.h"

namespace n3d {

namespace fs = std::filesystem;

void CiaView::load(const std::shared_ptr<ByteSource>& source, uint64_t offset) {
  src = source;
  base = offset;
  if (offset > src->size() || src->size() - offset < sizeof(CiaHeader))
    fail("CIA is too small");
  src->read(offset, &hdr, sizeof(hdr));
  if (hdr.header_size != sizeof(CiaHeader)) fail("CIA header size is invalid");
  if (hdr.type.get() != 0) fail("unsupported CIA type");

  cert_offset = align_up64(sizeof(CiaHeader), 0x40);
  tik_offset = align_up64(cert_offset + hdr.cert_size.get(), 0x40);
  tmd_offset = align_up64(tik_offset + hdr.tik_size.get(), 0x40);
  content_offset = align_up64(tmd_offset + hdr.tmd_size.get(), 0x40);
  meta_offset = align_up64(content_offset + hdr.content_size.get(), 0x40);
  footer_offset = align_up64(meta_offset + hdr.meta_size.get(), 0x40);
  footer_size = src->size() > base + footer_offset ? src->size() - base - footer_offset : 0;

  contents.clear();
  if (hdr.tmd_size.get() != 0) {
    TmdView tmd;
    tmd.load(src, base + tmd_offset);
    uint64_t cursor = 0;
    for (const TmdContentChunk& chunk : tmd.chunks) {
      CiaContent content;
      content.index = chunk.index.get();
      content.id = chunk.id.get();
      content.size = chunk.size.get();
      content.offset = base + content_offset + cursor;
      contents.push_back(content);
      cursor += align_up64(content.size, 0x10);
    }
  }
}

void print_cia_info(const CiaView& view, bool verbose) {
  std::printf("CIA\n");
  std::printf("  Header size:    0x%x\n", view.hdr.header_size.get());
  std::printf("  Type/version:   %u/%u\n", view.hdr.type.get(), view.hdr.version.get());
  std::printf("  Cert size:      0x%x\n", view.hdr.cert_size.get());
  std::printf("  Ticket size:    0x%x\n", view.hdr.tik_size.get());
  std::printf("  TMD size:       0x%x\n", view.hdr.tmd_size.get());
  std::printf("  Meta size:      0x%x\n", view.hdr.meta_size.get());
  std::printf("  Content size:   0x%llx\n",
              static_cast<unsigned long long>(view.hdr.content_size.get()));
  std::printf("  Sections: cert=0x%llx tik=0x%llx tmd=0x%llx content=0x%llx meta=0x%llx\n",
              static_cast<unsigned long long>(view.cert_offset),
              static_cast<unsigned long long>(view.tik_offset),
              static_cast<unsigned long long>(view.tmd_offset),
              static_cast<unsigned long long>(view.content_offset),
              static_cast<unsigned long long>(view.meta_offset));
  if (view.footer_size != 0) {
    std::printf("  Footer:         offset=0x%llx size=0x%llx\n",
                static_cast<unsigned long long>(view.footer_offset),
                static_cast<unsigned long long>(view.footer_size));
  }
  if (view.hdr.tik_size.get() != 0) {
    TikView tik;
    tik.load(view.src, view.base + view.tik_offset);
    print_tik_info(tik, verbose);
  }
  if (view.hdr.tmd_size.get() != 0) {
    TmdView tmd;
    tmd.load(view.src, view.base + view.tmd_offset);
    print_tmd_info(tmd, verbose);
  }
  std::printf("  Contents:\n");
  for (const CiaContent& content : view.contents) {
    std::printf("    index=%u id=0x%08x offset=0x%llx size=0x%llx\n", content.index,
                content.id, static_cast<unsigned long long>(content.offset),
                static_cast<unsigned long long>(content.size));
  }
}

int verify_cia(const CiaView& view, bool verbose) {
  int failures = 0;
  if (view.hdr.tmd_size.get() != 0) {
    TmdView tmd;
    tmd.load(view.src, view.base + view.tmd_offset);
    const uint64_t info_offset = view.base + view.tmd_offset + sizeof(TmdSignature) +
                                 sizeof(TmdHeader);
    const Bytes info_bytes =
        view.src->read(info_offset, sizeof(TmdContentInfo) * 64);
    const auto info_hash = sha256(info_bytes);
    if (std::memcmp(info_hash.data(), tmd.hdr.info_record_hash, 0x20) != 0) {
      std::printf("  [FAIL] TMD info-record hash\n");
      ++failures;
    } else if (verbose) {
      std::printf("  [ OK ] TMD info-record hash\n");
    }

    const Bytes tmd_header = view.src->read(view.base + view.tmd_offset + sizeof(TmdSignature),
                                            sizeof(TmdHeader));
    const auto tmd_hash = sha256(tmd_header);
    if (signature_is_blank(tmd.sig.data)) {
      if (verbose) std::printf("  [SKIP] TMD signature is blank\n");
    } else if (rsa2048_verify(tmd.sig.data, tmd_hash.data())) {
      std::printf("  [ OK ] TMD signature (3dstool test key)\n");
    } else {
      std::printf("  [SKIP] TMD signature (unknown key)\n");
    }

    for (const TmdContentChunk& chunk : tmd.chunks) {
      bool found = false;
      for (const CiaContent& content : view.contents) {
        if (content.index != chunk.index.get()) continue;
        found = true;
        const Bytes data = view.src->read(content.offset, static_cast<size_t>(content.size));
        const auto digest = sha256(data);
        if (std::memcmp(digest.data(), chunk.hash, 0x20) != 0) {
          std::printf("  [FAIL] content %u hash\n", content.index);
          ++failures;
        } else if (verbose) {
          std::printf("  [ OK ] content %u hash\n", content.index);
        }
        NcchView ncch;
        ncch.load(view.src, content.offset);
        if (ncch.valid) failures += verify_ncch(ncch, verbose);
        break;
      }
      if (!found) {
        std::printf("  [FAIL] TMD content %u is missing\n", chunk.index.get());
        ++failures;
      }
    }
  }

  if (view.hdr.tik_size.get() != 0) {
    TikView tik;
    tik.load(view.src, view.base + view.tik_offset);
    const Bytes body = view.src->read(view.base + view.tik_offset + sizeof(TikSignature),
                                      view.hdr.tik_size.get() - sizeof(TikSignature));
    const auto digest = sha256(body);
    if (signature_is_blank(tik.sig.data)) {
      if (verbose) std::printf("  [SKIP] ticket signature is blank\n");
    } else if (rsa2048_verify(tik.sig.data, digest.data())) {
      std::printf("  [ OK ] ticket signature (3dstool test key)\n");
    } else {
      std::printf("  [SKIP] ticket signature (unknown key)\n");
    }
  }
  return failures == 0 ? 0 : 1;
}

void extract_cia(const CiaView& view, const ExtractOptions& opts) {
  const fs::path out(opts.output);
  fs::create_directories(out);
  if (view.hdr.cert_size.get() != 0) {
    write_file((out / "certs.bin").string(),
               view.src->read(view.base + view.cert_offset, view.hdr.cert_size.get()));
  }
  if (view.hdr.tik_size.get() != 0) {
    write_file((out / "tik.bin").string(),
               view.src->read(view.base + view.tik_offset, view.hdr.tik_size.get()));
  }
  if (view.hdr.tmd_size.get() != 0) {
    write_file((out / "tmd.bin").string(),
               view.src->read(view.base + view.tmd_offset, view.hdr.tmd_size.get()));
  }
  if (view.hdr.meta_size.get() != 0) {
    write_file((out / "meta.bin").string(),
               view.src->read(view.base + view.meta_offset, view.hdr.meta_size.get()));
  }
  if (!opts.footer.empty()) {
    if (view.footer_size == 0) {
      std::fprintf(stderr, "warning: CIA has no footer to extract\n");
    } else {
      write_file(opts.footer, view.src->read(view.base + view.footer_offset,
                                             static_cast<size_t>(view.footer_size)));
    }
  }
  const fs::path content_dir = out / "content";
  fs::create_directories(content_dir);
  for (const CiaContent& content : view.contents) {
    if (opts.ncch_index >= 0 && static_cast<int>(content.index) != opts.ncch_index) continue;
    const std::string base_name = std::to_string(content.index) + ".ncch";
    write_file((content_dir / base_name).string(),
               view.src->read(content.offset, static_cast<size_t>(content.size)));
    if (opts.raw) continue;
    NcchView ncch;
    ncch.load(view.src, content.offset);
    if (!ncch.valid) continue;
    ExtractOptions sub = opts;
    sub.output = (content_dir / std::to_string(content.index)).string();
    extract_ncch(ncch, sub);
  }
}

}  // namespace n3d
