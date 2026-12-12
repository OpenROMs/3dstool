#include "n3dstool/crypto.h"

#include <mbedtls/aes.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/rsa.h>
#include <mbedtls/sha256.h>

#include <cstring>
#include <random>

#include "testkey.inc"

namespace n3d {
namespace {

bool blank(const uint8_t* p, size_t n) {
  bool all_zero = true;
  bool all_ff = true;
  for (size_t i = 0; i < n; ++i) {
    if (p[i] != 0x00) all_zero = false;
    if (p[i] != 0xFF) all_ff = false;
  }
  return all_zero || all_ff;
}

int import_test_key(mbedtls_rsa_context& ctx, bool private_key) {
  const Bytes n = from_hex(kTestRsaN);
  const Bytes e = from_hex(kTestRsaE);
  Bytes d, p, q, dp, dq, qi;
  if (private_key) {
    d = from_hex(kTestRsaD);
    p = from_hex(kTestRsaP);
    q = from_hex(kTestRsaQ);
    dp = from_hex(kTestRsaDP);
    dq = from_hex(kTestRsaDQ);
    qi = from_hex(kTestRsaQI);
  }
  int ret = mbedtls_rsa_import_raw(
      &ctx, n.data(), n.size(), p.empty() ? nullptr : p.data(), p.size(),
      q.empty() ? nullptr : q.data(), q.size(), d.empty() ? nullptr : d.data(), d.size(),
      e.data(), e.size());
  if (ret != 0) return ret;
  ret = mbedtls_rsa_complete(&ctx);
  if (ret != 0) return ret;
  (void)dp;
  (void)dq;
  (void)qi;
  return 0;
}

struct Rng {
  mbedtls_entropy_context entropy;
  mbedtls_ctr_drbg_context drbg;
  bool ready = false;

  Rng() {
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&drbg);
    const char* pers = "3dstool";
    if (mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy,
                              reinterpret_cast<const unsigned char*>(pers),
                              std::strlen(pers)) == 0) {
      ready = true;
    }
  }
  ~Rng() {
    mbedtls_ctr_drbg_free(&drbg);
    mbedtls_entropy_free(&entropy);
  }
  static int func(void* p, unsigned char* out, size_t len) {
    Rng* self = static_cast<Rng*>(p);
    return mbedtls_ctr_drbg_random(&self->drbg, out, len);
  }
};

}  // namespace

std::array<uint8_t, 32> sha256(const void* data, size_t len) {
  std::array<uint8_t, 32> digest{};
  mbedtls_sha256(static_cast<const unsigned char*>(data), len, digest.data(), 0);
  return digest;
}

void aes128_ctr(const uint8_t key[16], const uint8_t counter[16], const void* input,
                void* output, size_t len) {
  mbedtls_aes_context ctx;
  mbedtls_aes_init(&ctx);
  if (mbedtls_aes_setkey_enc(&ctx, key, 128) != 0) {
    mbedtls_aes_free(&ctx);
    fail("AES key setup failed");
  }
  unsigned char nonce_counter[16];
  unsigned char stream_block[16];
  std::memcpy(nonce_counter, counter, 16);
  std::memset(stream_block, 0, sizeof(stream_block));
  size_t nc_off = 0;
  const int ret = mbedtls_aes_crypt_ctr(
      &ctx, len, &nc_off, nonce_counter, stream_block,
      static_cast<const unsigned char*>(input), static_cast<unsigned char*>(output));
  mbedtls_aes_free(&ctx);
  if (ret != 0) fail("AES-CTR failed");
}

void aes128_cbc(const uint8_t key[16], const uint8_t iv[16], const void* input, void* output,
                size_t len, bool encrypt) {
  mbedtls_aes_context ctx;
  mbedtls_aes_init(&ctx);
  int ret = encrypt ? mbedtls_aes_setkey_enc(&ctx, key, 128)
                    : mbedtls_aes_setkey_dec(&ctx, key, 128);
  if (ret == 0) {
    unsigned char iv_copy[16];
    std::memcpy(iv_copy, iv, 16);
    ret = mbedtls_aes_crypt_cbc(&ctx, encrypt ? MBEDTLS_AES_ENCRYPT : MBEDTLS_AES_DECRYPT, len,
                                iv_copy, static_cast<const unsigned char*>(input),
                                static_cast<unsigned char*>(output));
  }
  mbedtls_aes_free(&ctx);
  if (ret != 0) fail("AES-CBC failed");
}

bool signature_is_blank(const uint8_t signature[256]) { return blank(signature, 256); }

bool rsa2048_verify(const uint8_t signature[256], const uint8_t hash[32]) {
  if (blank(signature, 256)) return false;
  mbedtls_rsa_context ctx;
  mbedtls_rsa_init(&ctx, MBEDTLS_RSA_PKCS_V15, 0);
  int ret = import_test_key(ctx, false);
  if (ret == 0) {
    ret = mbedtls_rsa_pkcs1_verify(&ctx, nullptr, nullptr, MBEDTLS_RSA_PUBLIC, MBEDTLS_MD_SHA256,
                                   32, hash, signature);
  }
  mbedtls_rsa_free(&ctx);
  return ret == 0;
}

bool rsa2048_sign(const uint8_t hash[32], uint8_t signature[256]) {
  mbedtls_rsa_context ctx;
  mbedtls_rsa_init(&ctx, MBEDTLS_RSA_PKCS_V15, 0);
  int ret = import_test_key(ctx, true);
  Rng rng;
  if (ret == 0 && rng.ready) {
    ret = mbedtls_rsa_pkcs1_sign(&ctx, Rng::func, &rng, MBEDTLS_RSA_PRIVATE, MBEDTLS_MD_SHA256, 32,
                                 hash, signature);
  }
  mbedtls_rsa_free(&ctx);
  if (ret != 0) {
    std::memset(signature, 0xFF, 256);
    return false;
  }
  return true;
}

void random_bytes(void* output, size_t len) {
  std::random_device rd;
  uint8_t* out = static_cast<uint8_t*>(output);
  for (size_t i = 0; i < len; ++i) out[i] = static_cast<uint8_t>(rd());
}

}  // namespace n3d
