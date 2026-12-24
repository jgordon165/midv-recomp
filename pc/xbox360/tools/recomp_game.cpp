// The recompiler for the console: recomp_game <rom zip> <version> <path> [parts]. The game's own loaders put its
// programs into memory (1200 frames, nobody plays, everything interpreted), then the code found there is written as C++,
// <path>_<k>.cpp and <path>_dcs_<k>.cpp. Built for 32-bit big-endian PowerPC and run by qemu, because the files check
// that the CPU objects are laid out as in this program: the console's word size.
// What it writes is the game's code: never publish it, or a program built from it.
#include "../machine_setup.h"
#include <cstdio>
#include <cstdlib>
#include <memory>

int main(int argc, char **argv)
{
	if (argc < 4) { std::fprintf(stderr, "recomp_game <rom zip> <version> <path> [parts]\n"); return 2; }
	const int parts = argc > 4 ? std::atoi(argv[4]) : 16;
	const int frames = std::getenv("RECOMP_FRAMES") ? std::atoi(std::getenv("RECOMP_FRAMES")) : 1200;
	auto m = std::make_unique<MidVUnit>();
	std::string err;
	if (!m->load_roms(argv[1], argv[2], err)) { std::fprintf(stderr, "recomp_game: %s\n", err.c_str()); return 1; }
	tms320c3x_device &cpu = m->cpu_debug();
	adsp21xx_device &dsp = m->dcs()->cpu_debug();
	cpu.jit_enabled = dsp.jit_enabled = false;
	cpu.recomp_collect = dsp.recomp_collect = true;
	m->skip_raster = true;
	m->fixed_clock = true;
	midv_start(*m);
	for (int f = 1; f <= frames; f++)
	{
		m->run_frame();
		if (f % 200 == 0) std::fprintf(stderr, "recomp_game: frame %d of %d\n", f, frames);
	}
	cpu.recomp_variable = m->patch_sites();
	std::vector<std::vector<uint32_t>> images = m->patch_images();
	images.resize(1);   // (the console offers none of the settings that patch the program)
	cpu.recomp_images = &images;
	cpu.recomp_follow();
	dsp.recomp_follow();
	if (!cpu.recomp_write(argv[3], argv[2], parts) || !dsp.recomp_write((std::string(argv[3]) + "_dcs").c_str(), argv[2], 2))
	{
		std::fprintf(stderr, "recomp_game: nothing written\n");
		return 1;
	}
	return 0;
}
