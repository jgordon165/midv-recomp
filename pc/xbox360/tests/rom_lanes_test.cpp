// The ROM loader's byte lanes: four byte-wide ROMs make the same 32-bit words, two halves the same 16-bit words, on any host.
#include "compat/rom_lanes.h"
#include <cstdint>
#include <cstdio>
#include <cstring>

int main()
{
	uint32_t w[2] = {};
	uint16_t h[4] = {};
	for (size_t i = 0; i < 8; i++)
	{
		reinterpret_cast<unsigned char *>(w)[rom_byte32(i)] = static_cast<unsigned char>(0x10 + i);
		reinterpret_cast<unsigned char *>(h)[rom_byte16(i)] = static_cast<unsigned char>(0x20 + i);
	}
	const bool ok = w[0] == 0x13121110u && w[1] == 0x17161514u && h[0] == 0x2120 && h[1] == 0x2322 && h[3] == 0x2726;
	std::printf("rom lanes %08X %08X %04X %04X: %s\n", unsigned(w[0]), unsigned(w[1]), h[0], h[3], ok ? "ok" : "WRONG");
	return ok ? 0 : 1;
}
