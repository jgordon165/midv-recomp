// The whole machine from a ROM set: game_probe <zip> <version> <frames>. A line every 60 frames with a hash of the RAM,
// the picture (software renderer) and the sound so far. The PC and big-endian PowerPC must print the same.
#include "machine/midvunit.h"
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace {
uint64_t fnv(uint64_t h, uint32_t v) { for (int i = 0; i < 4; i++) { h ^= (v >> (i * 8)) & 0xff; h *= 1099511628211ull; } return h; }
constexpr uint64_t kStart = 1469598103934665603ull;
}

int main(int argc, char **argv)
{
	if (argc < 4) { std::fprintf(stderr, "game_probe <zip> <version: 4.5, world-2.5, offroad-1.63 ...> <frames>\n"); return 2; }
	auto m = std::make_unique<MidVUnit>();
	std::string err;
	if (!m->load_roms(argv[1], argv[2], err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
	if (m->is_world()) m->inputs.dsw = 0xf9ec;      // (as main_headless.cpp: no link, USA coinage)
	if (m->is_offroad()) m->inputs.dsw = 0xfffd;
	m->fixed_clock = true;
	uint64_t sound = kStart;
	size_t samples = 0;
	m->on_audio = [&](const int16_t *b, int n, double) { for (int i = 0; i < n; i++) sound = fnv(sound, uint16_t(b[i])); samples += size_t(n); };
	m->reset();
	const int frames = std::atoi(argv[3]);
	for (int f = 1; f <= frames; f++)
	{
		m->run_frame();
		if (f % 60 && f != frames) continue;
		uint64_t ram = kStart, pic = kStart;
		for (uint32_t a = 0; a < 0x20000; a++) ram = fnv(ram, m->ram_peek(a));
		for (int y = 0; y < m->screen_h(); y++) for (int x = 0; x < m->screen_w(); x++) pic = fnv(pic, m->frame_rgba()[y * MidVUnit::FRAME_STRIDE + x] & 0xffffff);
		std::printf("frame %d ram %016llX picture %016llX sound %016llX %zu\n", f, (unsigned long long)ram, (unsigned long long)pic, (unsigned long long)sound, samples);
	}
	return 0;
}
