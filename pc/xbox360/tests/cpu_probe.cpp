// Both processor cores without any ROM: random instructions on random registers and memory, a hash of everything they
// leave per group of instructions. The PC's output and big-endian PowerPC's must be the same text.
#include "cpu/adsp2100/adsp2100.h"
#include "cpu/tms320c3x/tms320c3x.h"
#include <cstdio>
#include <memory>
#include <vector>

namespace {
uint32_t seed = 0x2545F491u;
uint32_t rnd() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
struct Hash
{
	uint64_t h = 1469598103934665603ull;
	void add(uint32_t v) { for (int i = 0; i < 4; i++) { h ^= (v >> (i * 8)) & 0xff; h *= 1099511628211ull; } }
};

// ---- TMS320C31: all of its 16 MB of address space is one 4K page
void c31()
{
	using Cpu = tms320c3x_device;
	std::vector<uint32_t> page(Cpu::PAGE_WORDS);
	auto bus = std::make_unique<Cpu::bus_t>();
	for (int i = 0; i < Cpu::PAGE_COUNT; i++) { bus->rpage[i] = page.data(); bus->wpage[i] = page.data(); }
	auto cpu = std::make_unique<Cpu>(bus.get());
	for (uint32_t group = 0; group < 256; group++)   // the opcode's top byte
	{
		Hash h;
		for (int n = 0; n < 4000; n++)
		{
			cpu->reset();
			cpu->crashed = true;   // (no message for an instruction the core lacks: random words hit many)
			for (uint32_t &w : page) w = 0;
			for (int i = 0; i < 64; i++) page[rnd() & 0xfff] = rnd();
			auto s = std::make_unique<Cpu::State>();
			cpu->save_state(*s);
			for (int r = 0; r < 28; r++) { s->r[r].i32[0] = rnd(); s->r[r].i32[1] = r < 8 ? rnd() & 0xff : 0; }
			for (int r = 8; r < 21; r++) s->r[r].i32[0] &= 0xffffff;
			s->r[21].i32[0] &= 0x7f;                          // ST: the flags, no repeat mode, no interrupts
			s->r[22].i32[0] = s->r[23].i32[0] = 0;            // IE, IF
			s->bkmask = 0xffffffffu;
			s->pc = 0x100;
			page[0x100] = (group << 24) | (rnd() & 0xffffff);
			for (int i = 1; i < 5; i++) page[0x100 + i] = 0x0c800000;   // NOP: what follows a delayed branch
			cpu->load_state(*s);
			cpu->run(1);
			cpu->save_state(*s);
			for (int r = 0; r < 28; r++) { h.add(s->r[r].i32[0]); if (r < 8) h.add(s->r[r].i32[1] & 0xff); }
			h.add(s->pc); h.add(uint32_t(s->icount));
			for (uint32_t w : page) if (w) h.add(w);
		}
		std::printf("c31 %02X %016llX\n", unsigned(group), static_cast<unsigned long long>(h.h));
	}
	Hash h;
	for (int i = 0; i < 2000000; i++)
	{
		const uint32_t v = rnd();
		h.add(Cpu::double_to_fp(Cpu::fp_to_double(v)));
		h.add(Cpu::float_to_fp(Cpu::fp_to_float(v)));
	}
	std::printf("c31 conversions %016llX\n", static_cast<unsigned long long>(h.h));
}

// ---- ADSP-2105: program and data RAM filled with random words, run as they come
void adsp()
{
	using Cpu = adsp21xx_device;
	std::vector<uint32_t> prog(0x4000);
	std::vector<uint16_t> data(0x4000);
	auto bus = std::make_unique<Cpu::bus_t>();
	for (int i = 0; i < Cpu::PAGE_COUNT; i++)
	{
		bus->ppage[i] = &prog[size_t(i) * Cpu::PAGE_WORDS];
		bus->drpage[i] = bus->dwpage[i] = &data[size_t(i) * Cpu::PAGE_WORDS];
	}
	for (int run = 0; run < 64; run++)
	{
		Hash h;
		for (uint16_t &w : data) w = uint16_t(rnd());
		for (uint32_t &w : prog)
		{
			// computing, moves and memory; the jumps and mode changes would only end most runs in a loop
			static const uint8_t tops[] = {0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x20, 0x22, 0x24, 0x26, 0x28, 0x2a, 0x2c, 0x2e,
			                               0x40, 0x44, 0x48, 0x4c, 0x50, 0x54, 0x58, 0x60, 0x68, 0x70, 0x78, 0x80, 0x90, 0xa0, 0xb0, 0xc0, 0xd0, 0xe0, 0xf0};
			const uint32_t top = tops[rnd() % sizeof tops];
			w = (top << 16) | (rnd() & (top >= 0x40 ? 0x3ffff : 0xffff));
			if (top >= 0x40) w ^= rnd() & 0x030000;
		}
		auto cpu = std::make_unique<Cpu>(bus.get());
		cpu->jit_enabled = false;
		cpu->reset();
		for (int i = 0; i < 8; i++) cpu->set_ireg_state(i, rnd());
		cpu->run(12000);
		for (uint32_t w : prog) h.add(w);
		for (uint16_t w : data) h.add(w);
		for (int i = 0; i < 8; i++) { h.add(cpu->ireg(i)); h.add(uint32_t(cpu->mreg(i))); h.add(cpu->lreg(i)); }
		h.add(cpu->pc());
		std::printf("adsp %02d %016llX\n", run, static_cast<unsigned long long>(h.h));
	}
}
}

int main() { c31(); adsp(); return 0; }
