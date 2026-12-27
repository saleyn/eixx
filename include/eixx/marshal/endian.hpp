#pragma once

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

namespace eixx {

/// Store the bytes of \a n to \a s in big-endian order.
template <typename T>
inline void store_be(char* s, T n) {
  unsigned char l_bytes[sizeof(T)];
  std::memcpy(l_bytes, &n, sizeof(T));
  if constexpr (std::endian::native == std::endian::little)
    std::reverse(l_bytes, l_bytes + sizeof(T));
  std::memcpy(s, l_bytes, sizeof(T));
}

template <typename T>
inline void put_be(char*& s, T n) {
  store_be<T>(s, n);
  s += sizeof(T);
}

/// Load a big-endian T from \a s.
template <typename T>
inline T cast_be(const char* s) {
  unsigned char l_bytes[sizeof(T)];
  std::memcpy(l_bytes, s, sizeof(T));
  if constexpr (std::endian::native == std::endian::little)
    std::reverse(l_bytes, l_bytes + sizeof(T));
  T l_n;
  std::memcpy(&l_n, l_bytes, sizeof(T));
  return l_n;
}

template <typename T, typename Ch>
inline void get_be(const Ch*& s, T& n) {
    n = cast_be<T>(s);
    s += sizeof(T);
}

inline void put8   (char*& s, uint8_t n ) { put_be(s, n); }
inline void put16be(char*& s, uint16_t n) { put_be(s, n); }
inline void put32be(char*& s, uint32_t n) { put_be(s, n); }
inline void put64be(char*& s, uint64_t n) { put_be(s, n); }

inline uint8_t  get8   (const char*& s) { uint8_t  n; get_be(s, n); return n; }
inline uint16_t get16be(const char*& s) { uint16_t n; get_be(s, n); return n; }
inline uint32_t get32be(const char*& s) { uint32_t n; get_be(s, n); return n; }
inline uint64_t get64be(const char*& s) { uint64_t n; get_be(s, n); return n; }

} // namespace eixx

