#include "vrp/io/sha256.hpp"

#include <array>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace vrp::io {
namespace {

// FIPS 180-4 §4.2.2 round constants (the first 32 bits of the fractional parts of the cube
// roots of the first 64 primes). Values verified against the OpenSSL implementation in
// crypto/sha/sha256.c.
constexpr std::array<std::uint32_t, 64> kK = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};


// FIPS 180-4 right rotation.
std::uint32_t rotr(std::uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

std::string transform(std::vector<std::uint8_t> bytes) {
  std::array<std::uint32_t, 8> state = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
  const std::uint64_t bit_length = static_cast<std::uint64_t>(bytes.size()) * 8ULL;
  bytes.push_back(0x80);
  while (bytes.size() % 64 != 56) bytes.push_back(0x00);
  for (int i = 7; i >= 0; --i) bytes.push_back(static_cast<std::uint8_t>((bit_length >> (i * 8)) & 0xffULL));

  for (std::size_t chunk = 0; chunk < bytes.size(); chunk += 64) {
    std::array<std::uint32_t, 64> w{};
    for (std::size_t i = 0; i < 16; ++i) {
      w[i] = (static_cast<std::uint32_t>(bytes[chunk + 4 * i]) << 24) |
             (static_cast<std::uint32_t>(bytes[chunk + 4 * i + 1]) << 16) |
             (static_cast<std::uint32_t>(bytes[chunk + 4 * i + 2]) << 8) |
             static_cast<std::uint32_t>(bytes[chunk + 4 * i + 3]);
    }
    for (std::size_t i = 16; i < 64; ++i) {
      const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
      const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    std::array<std::uint32_t, 8> a = state;
    for (std::size_t i = 0; i < 64; ++i) {
      const std::uint32_t s1 = rotr(a[4], 6) ^ rotr(a[4], 11) ^ rotr(a[4], 25);
      const std::uint32_t ch = (a[4] & a[5]) ^ ((~a[4]) & a[6]);
      const std::uint32_t temp1 = a[7] + s1 + ch + kK[i] + w[i];
      const std::uint32_t s0 = rotr(a[0], 2) ^ rotr(a[0], 13) ^ rotr(a[0], 22);
      const std::uint32_t maj = (a[0] & a[1]) ^ (a[0] & a[2]) ^ (a[1] & a[2]);
      const std::uint32_t temp2 = s0 + maj;
      a = {temp1 + temp2, a[0], a[1], a[2], a[3] + temp1, a[4], a[5], a[6]};
    }
    for (std::size_t i = 0; i < 8; ++i) state[i] += a[i];
  }

  std::ostringstream out;
  for (const std::uint32_t value : state) out << std::hex << std::setw(8) << std::setfill('0') << value;
  return out.str();
}

}  // namespace

std::string sha256_hex(const std::string& bytes) {
  std::vector<std::uint8_t> data(bytes.begin(), bytes.end());
  return transform(std::move(data));
}

std::string sha256_file(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) throw std::runtime_error("cannot hash " + path.string());
  std::vector<std::uint8_t> data;
  std::array<char, 65536> buffer{};
  while (in.read(buffer.data(), static_cast<std::streamsize>(buffer.size())) || in.gcount() > 0) {
    const char* begin = buffer.data();
    data.insert(data.end(), begin, begin + in.gcount());
  }
  return transform(std::move(data));
}

}  // namespace vrp::io
