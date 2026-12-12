#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace n3d {

using Bytes = std::vector<uint8_t>;

class Error : public std::runtime_error {
 public:
  explicit Error(const std::string& msg) : std::runtime_error(msg) {}
};

[[noreturn]] inline void fail(const std::string& msg) { throw Error(msg); }

inline bool little_endian_host() {
  const uint16_t v = 1;
  return *reinterpret_cast<const uint8_t*>(&v) == 1;
}

template <typename T>
T bswap(T value) {
  static_assert(std::is_integral<T>::value && std::is_unsigned<T>::value,
                "bswap requires an unsigned integer");
  T out = 0;
  for (size_t i = 0; i < sizeof(T); ++i) {
    out = static_cast<T>((out << 8) | (value & 0xFF));
    value = static_cast<T>(value >> 8);
  }
  return out;
}

// Little-endian field stored as bytes, safe inside packed structs.
template <typename T>
struct le {
  uint8_t raw[sizeof(T)];

  T get() const {
    T v;
    std::memcpy(&v, raw, sizeof(T));
    return little_endian_host() ? v : bswap(v);
  }
  void set(T v) {
    if (!little_endian_host()) v = bswap(v);
    std::memcpy(raw, &v, sizeof(T));
  }
  operator T() const { return get(); }
  le& operator=(T v) {
    set(v);
    return *this;
  }
};
static_assert(sizeof(le<uint32_t>) == 4, "le<uint32_t> must be 4 bytes");

// Big-endian field stored as bytes, safe inside packed structs.
template <typename T>
struct be {
  uint8_t raw[sizeof(T)];

  T get() const {
    T v;
    std::memcpy(&v, raw, sizeof(T));
    return little_endian_host() ? bswap(v) : v;
  }
  void set(T v) {
    if (little_endian_host()) v = bswap(v);
    std::memcpy(raw, &v, sizeof(T));
  }
  operator T() const { return get(); }
  be& operator=(T v) {
    set(v);
    return *this;
  }
};
static_assert(sizeof(be<uint32_t>) == 4, "be<uint32_t> must be 4 bytes");

inline uint16_t rd_le16(const void* p) {
  uint16_t v;
  std::memcpy(&v, p, sizeof(v));
  return little_endian_host() ? v : bswap(v);
}
inline uint32_t rd_le32(const void* p) {
  uint32_t v;
  std::memcpy(&v, p, sizeof(v));
  return little_endian_host() ? v : bswap(v);
}
inline uint64_t rd_le64(const void* p) {
  uint64_t v;
  std::memcpy(&v, p, sizeof(v));
  return little_endian_host() ? v : bswap(v);
}
inline uint16_t rd_be16(const void* p) {
  uint16_t v;
  std::memcpy(&v, p, sizeof(v));
  return little_endian_host() ? bswap(v) : v;
}
inline uint32_t rd_be32(const void* p) {
  uint32_t v;
  std::memcpy(&v, p, sizeof(v));
  return little_endian_host() ? bswap(v) : v;
}
inline uint64_t rd_be64(const void* p) {
  uint64_t v;
  std::memcpy(&v, p, sizeof(v));
  return little_endian_host() ? bswap(v) : v;
}
inline void wr_le16(void* p, uint16_t v) {
  if (!little_endian_host()) v = bswap(v);
  std::memcpy(p, &v, sizeof(v));
}
inline void wr_le32(void* p, uint32_t v) {
  if (!little_endian_host()) v = bswap(v);
  std::memcpy(p, &v, sizeof(v));
}
inline void wr_le64(void* p, uint64_t v) {
  if (!little_endian_host()) v = bswap(v);
  std::memcpy(p, &v, sizeof(v));
}
inline void wr_be16(void* p, uint16_t v) {
  if (little_endian_host()) v = bswap(v);
  std::memcpy(p, &v, sizeof(v));
}
inline void wr_be32(void* p, uint32_t v) {
  if (little_endian_host()) v = bswap(v);
  std::memcpy(p, &v, sizeof(v));
}
inline void wr_be64(void* p, uint64_t v) {
  if (little_endian_host()) v = bswap(v);
  std::memcpy(p, &v, sizeof(v));
}

inline uint32_t align_up(uint32_t v, uint32_t a) {
  return (v + a - 1) & ~(a - 1);
}
inline uint64_t align_up64(uint64_t v, uint64_t a) {
  return (v + a - 1) & ~(a - 1);
}

std::string to_hex(const uint8_t* data, size_t len);
inline std::string to_hex(const Bytes& data) { return to_hex(data.data(), data.size()); }
Bytes from_hex(const std::string& text);

Bytes read_file(const std::string& path);
void write_file(const std::string& path, const void* data, size_t len);
inline void write_file(const std::string& path, const Bytes& data) {
  write_file(path, data.data(), data.size());
}

std::array<uint8_t, 32> sha256(const void* data, size_t len);
inline std::array<uint8_t, 32> sha256(const Bytes& data) {
  return sha256(data.data(), data.size());
}

std::string utf16le_to_utf8(const uint8_t* data, size_t len);
Bytes utf8_to_utf16le(const std::string& text);

std::string base_name(const std::string& path);
bool ends_with(const std::string& text, const std::string& suffix);

class ByteSource {
 public:
  virtual ~ByteSource() = default;
  virtual uint64_t size() const = 0;
  virtual void read(uint64_t offset, void* dst, size_t len) const = 0;
  Bytes read(uint64_t offset, size_t len) const;
};

class MemorySource : public ByteSource {
 public:
  using ByteSource::read;
  explicit MemorySource(Bytes data) : data_(std::move(data)) {}
  uint64_t size() const override { return data_.size(); }
  void read(uint64_t offset, void* dst, size_t len) const override;
  const Bytes& data() const { return data_; }

 private:
  Bytes data_;
};

class FileSource : public ByteSource {
 public:
  using ByteSource::read;
  explicit FileSource(const std::string& path);
  uint64_t size() const override { return size_; }
  void read(uint64_t offset, void* dst, size_t len) const override;

 private:
  std::string path_;
  uint64_t size_ = 0;
};

struct OptSpec {
  std::vector<std::string> names;
  bool takes_value = false;
  std::string canonical;
};

class Args {
 public:
  std::vector<std::string> positional;
  std::map<std::string, std::vector<std::string>> values;
  std::set<std::string> flags;

  static Args parse(int argc, char** argv, const std::vector<OptSpec>& specs);
  bool has(const std::string& name) const;
  std::string get(const std::string& name, const std::string& def = "") const;
  std::vector<std::string> all(const std::string& name) const;
};

}  // namespace n3d
