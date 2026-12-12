#include "n3dstool/common.h"

#include <filesystem>
#include <sstream>

namespace n3d {

namespace fs = std::filesystem;

std::string to_hex(const uint8_t* data, size_t len) {
  static const char* digits = "0123456789abcdef";
  std::string out;
  out.resize(len * 2);
  for (size_t i = 0; i < len; ++i) {
    out[i * 2] = digits[data[i] >> 4];
    out[i * 2 + 1] = digits[data[i] & 0xF];
  }
  return out;
}

Bytes from_hex(const std::string& text) {
  std::string clean;
  clean.reserve(text.size());
  for (char c : text) {
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ':' || c == '-') continue;
    clean.push_back(c);
  }
  if (clean.size() % 2 != 0) fail("hex string has an odd number of digits");
  Bytes out(clean.size() / 2);
  for (size_t i = 0; i < out.size(); ++i) {
    auto nibble = [](char c) -> int {
      if (c >= '0' && c <= '9') return c - '0';
      if (c >= 'a' && c <= 'f') return c - 'a' + 10;
      if (c >= 'A' && c <= 'F') return c - 'A' + 10;
      return -1;
    };
    const int hi = nibble(clean[i * 2]);
    const int lo = nibble(clean[i * 2 + 1]);
    if (hi < 0 || lo < 0) fail("invalid hex string");
    out[i] = static_cast<uint8_t>((hi << 4) | lo);
  }
  return out;
}

Bytes read_file(const std::string& path) {
  std::ifstream in(fs::path(path), std::ios::binary);
  if (!in) fail("cannot open '" + path + "'");
  in.seekg(0, std::ios::end);
  const std::streamoff size = in.tellg();
  if (size < 0) fail("cannot read '" + path + "'");
  in.seekg(0, std::ios::beg);
  Bytes data(static_cast<size_t>(size));
  if (!data.empty()) in.read(reinterpret_cast<char*>(data.data()), size);
  if (!in) fail("cannot read '" + path + "'");
  return data;
}

void write_file(const std::string& path, const void* data, size_t len) {
  const fs::path p(path);
  if (p.has_parent_path()) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
  }
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  if (!out) fail("cannot create '" + path + "'");
  if (len != 0) out.write(static_cast<const char*>(data), static_cast<std::streamsize>(len));
  if (!out) fail("cannot write '" + path + "'");
}

Bytes ByteSource::read(uint64_t offset, size_t len) const {
  Bytes out(len);
  if (len != 0) read(offset, out.data(), len);
  return out;
}

void MemorySource::read(uint64_t offset, void* dst, size_t len) const {
  if (offset > data_.size() || len > data_.size() - offset)
    fail("read past end of memory buffer");
  if (len != 0) std::memcpy(dst, data_.data() + offset, len);
}

FileSource::FileSource(const std::string& path) : path_(path) {
  std::error_code ec;
  const uintmax_t size = fs::file_size(fs::path(path), ec);
  if (ec) fail("cannot stat '" + path + "'");
  size_ = static_cast<uint64_t>(size);
}

void FileSource::read(uint64_t offset, void* dst, size_t len) const {
  if (offset > size_ || len > size_ - offset) fail("read past end of '" + path_ + "'");
  std::ifstream in(fs::path(path_), std::ios::binary);
  if (!in) fail("cannot open '" + path_ + "'");
  in.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
  if (len != 0) in.read(static_cast<char*>(dst), static_cast<std::streamsize>(len));
  if (!in) fail("cannot read '" + path_ + "'");
}

std::string utf16le_to_utf8(const uint8_t* data, size_t len) {
  std::string out;
  const size_t units = len / 2;
  for (size_t i = 0; i < units; ++i) {
    uint32_t cp = rd_le16(data + i * 2);
    if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < units) {
      const uint32_t lo = rd_le16(data + (i + 1) * 2);
      if (lo >= 0xDC00 && lo <= 0xDFFF) {
        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
        ++i;
      }
    }
    if (cp < 0x80) {
      out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
      out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
      out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
      out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
  }
  return out;
}

Bytes utf8_to_utf16le(const std::string& text) {
  Bytes out;
  size_t i = 0;
  while (i < text.size()) {
    uint32_t cp = static_cast<uint8_t>(text[i++]);
    if (cp < 0x80) {
      // as-is
    } else if ((cp & 0xE0) == 0xC0 && i < text.size()) {
      const uint8_t b1 = static_cast<uint8_t>(text[i++]);
      cp = ((cp & 0x1F) << 6) | (b1 & 0x3F);
    } else if ((cp & 0xF0) == 0xE0 && i + 1 < text.size()) {
      const uint8_t b1 = static_cast<uint8_t>(text[i++]);
      const uint8_t b2 = static_cast<uint8_t>(text[i++]);
      cp = ((cp & 0x0F) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F);
    } else if ((cp & 0xF8) == 0xF0 && i + 2 < text.size()) {
      const uint8_t b1 = static_cast<uint8_t>(text[i++]);
      const uint8_t b2 = static_cast<uint8_t>(text[i++]);
      const uint8_t b3 = static_cast<uint8_t>(text[i++]);
      cp = ((cp & 0x07) << 18) | ((b1 & 0x3F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F);
    } else {
      cp = '?';
    }
    if (cp < 0x10000) {
      out.push_back(static_cast<uint8_t>(cp & 0xFF));
      out.push_back(static_cast<uint8_t>(cp >> 8));
    } else {
      cp -= 0x10000;
      const uint16_t hi = static_cast<uint16_t>(0xD800 + (cp >> 10));
      const uint16_t lo = static_cast<uint16_t>(0xDC00 + (cp & 0x3FF));
      out.push_back(static_cast<uint8_t>(hi & 0xFF));
      out.push_back(static_cast<uint8_t>(hi >> 8));
      out.push_back(static_cast<uint8_t>(lo & 0xFF));
      out.push_back(static_cast<uint8_t>(lo >> 8));
    }
  }
  return out;
}

std::string base_name(const std::string& path) {
  const size_t pos = path.find_last_of("/\\");
  return pos == std::string::npos ? path : path.substr(pos + 1);
}

bool ends_with(const std::string& text, const std::string& suffix) {
  return text.size() >= suffix.size() &&
         text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

Args Args::parse(int argc, char** argv, const std::vector<OptSpec>& specs) {
  std::map<std::string, const OptSpec*> by_name;
  for (const OptSpec& spec : specs) {
    for (const std::string& name : spec.names) by_name[name] = &spec;
  }

  Args args;
  bool positional_only = false;
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (positional_only) {
      args.positional.push_back(arg);
      continue;
    }
    if (arg == "--") {
      positional_only = true;
      continue;
    }
    if (arg.size() >= 2 && arg[0] == '-') {
      std::string name = arg;
      std::string inline_value;
      bool has_inline = false;
      const size_t eq = arg.find('=');
      if (eq != std::string::npos) {
        name = arg.substr(0, eq);
        inline_value = arg.substr(eq + 1);
        has_inline = true;
      }
      const auto it = by_name.find(name);
      if (it == by_name.end()) fail("unknown option '" + name + "'");
      const OptSpec& spec = *it->second;
      if (spec.takes_value) {
        std::string value;
        if (has_inline) {
          value = inline_value;
        } else {
          if (i + 1 >= argc) fail("option '" + name + "' requires a value");
          value = argv[++i];
        }
        args.values[spec.canonical].push_back(value);
      } else {
        if (has_inline) fail("option '" + name + "' does not take a value");
        args.flags.insert(spec.canonical);
      }
      continue;
    }
    args.positional.push_back(arg);
  }
  return args;
}

bool Args::has(const std::string& name) const {
  return flags.count(name) != 0 || values.count(name) != 0;
}

std::string Args::get(const std::string& name, const std::string& def) const {
  const auto it = values.find(name);
  if (it == values.end() || it->second.empty()) return def;
  return it->second.back();
}

std::vector<std::string> Args::all(const std::string& name) const {
  const auto it = values.find(name);
  if (it == values.end()) return {};
  return it->second;
}

}  // namespace n3d
