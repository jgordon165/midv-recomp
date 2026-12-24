// Where a ROM's byte lies in the host's words. The boards' ROMs are little-endian bytes of 16 and 32-bit words; the
// machine keeps words of the host. On a little-endian host the two agree; a big-endian one has the bytes the other way.
#pragma once

#include <bit>
#include <cstddef>

constexpr size_t rom_byte32(size_t o) { return std::endian::native == std::endian::little ? o : o ^ 3; }
constexpr size_t rom_byte16(size_t o) { return std::endian::native == std::endian::little ? o : o ^ 1; }
