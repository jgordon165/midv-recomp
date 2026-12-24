// A program for each processor made of random instructions, with routines, calls, branches and returns: what the
// recompiler needs to find code, without any game's. The same program on every host (a fixed seed).
#pragma once
#include "cpu/adsp2100/adsp2100.h"
#include "cpu/tms320c3x/tms320c3x.h"
#include <memory>
#include <vector>

struct Rng
{
	uint32_t s;
	uint32_t operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
};

struct SynthC31
{
	using Cpu = tms320c3x_device;
	static constexpr uint32_t kRoutines = 48, kFirst = 0x400, kLength = 100;
	std::vector<uint32_t> prog = std::vector<uint32_t>(0x20000), data = std::vector<uint32_t>(Cpu::PAGE_WORDS * 2);
	std::unique_ptr<Cpu::bus_t> bus = std::make_unique<Cpu::bus_t>();
	std::unique_ptr<Cpu> cpu;

	SynthC31()
	{
		Rng r{0x1234567u};
		// the program is read-only to itself (writes there go to the data); everything above it is the data, over and over
		for (int p = 0; p < Cpu::PAGE_COUNT; p++)
		{
			uint32_t *d = data.data() + size_t(p & 1) * Cpu::PAGE_WORDS;
			bus->rpage[p] = p < 32 ? prog.data() + size_t(p) * Cpu::PAGE_WORDS : d;
			bus->wpage[p] = d;
		}
		for (uint32_t &w : data) w = r();
		for (int v = 0; v < 0x40; v++) prog[size_t(v)] = 0x100;
		uint32_t at = 0x100;
		prog[at++] = 0x08740000u | 0x4000;                                   // LDI 4000h, SP: a stack inside the data
		for (uint32_t k = 0; k < kRoutines; k++) prog[at++] = 0x62000000u | (kFirst + k * kLength);   // CALL
		prog[at++] = 0x60000100u;                                            // BR to the start
		for (uint32_t k = 0; k < kRoutines; k++) routine(r, kFirst + k * kLength);
		cpu = std::make_unique<Cpu>(bus.get());
		cpu->refresh_hooks();
		cpu->reset();
		cpu->set_pc(0x100);
	}
	void routine(Rng &r, uint32_t base)
	{
		uint32_t a = base;
		const uint32_t end = base + 90;
		while (a < end)
		{
			const uint32_t what = r() % 24;
			if (what == 0 && a + 12 < end) prog[a++] = 0x6A000000u | ((r() % 11) << 16) | (1 + r() % 8);       // Bcond, forward
			else if (what == 1 && a + 12 < end) { prog[a++] = 0x6A200000u | ((r() % 11) << 16) | (1 + r() % 6); for (int i = 0; i < 3; i++) prog[a++] = plain(r); }   // BcondD
			else if (what == 2) { prog[a++] = 0x139B0000u | (r() % 12); prog[a++] = plain(r); }                 // RPTS
			else prog[a++] = plain(r);
		}
		while (a < base + kLength - 1) prog[a++] = 0x0c800000u;                                              // NOP
		prog[a] = 0x78800000u;                                                                              // RETSU
	}
	// computing and memory, never SP, ST or the interrupt registers
	static uint32_t plain(Rng &r)
	{
		for (;;)
		{
			const uint32_t op = r(), top = op >> 24;
			if (top < 0x20)
			{
				static const uint8_t good[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 13, 14, 16, 18, 19, 20, 21, 22, 23, 24, 26, 27, 32, 34, 40, 42, 45, 46, 47, 48, 49, 50, 51, 52, 53};
				const uint32_t opc = good[r() % sizeof good], mode = (op >> 21) & 3;
				if ((opc == 40 || opc == 42) && (mode == 0 || mode == 3)) continue;   // (a store goes to memory)
				if (mode == 0) return (opc << 23) | (op & 0x000f0000u) | (r() & 15);
				if (mode == 2) return (opc << 23) | (mode << 21) | (op & 0x000f0000u) | (indirect(r) << 8) | (r() & 0xff);
				return (opc << 23) | (mode << 21) | (op & 0x000fffffu);
			}
			if (top >= 0x40 && top < 0x60)                                    // LDFcond, LDIcond
			{
				const uint32_t mode = (op >> 21) & 3, base = op & 0xff8f0000u;
				if (((op >> 23) & 31) > 20) continue;
				if (mode == 0) return base | (r() & 15);
				if (mode == 2) return base | (mode << 21) | (indirect(r) << 8) | (r() & 0xff);
				return base | (mode << 21) | (op & 0xffff);
			}
			if (top >= 0x80 && top < 0xE0) return (op & 0xffff0000u) | (indirect1(r) << 8) | indirect1(r);   // the parallel ones
		}
	}
	static uint32_t indirect(Rng &r) { static const uint8_t m[] = {0, 1, 2, 3, 4, 5, 8, 9, 10, 11, 12, 13, 16, 17, 18, 19, 20, 21, 24}; return (uint32_t(m[r() % sizeof m]) << 3) | (r() & 7); }
	static uint32_t indirect1(Rng &r) { static const uint8_t m[] = {0, 1, 2, 3, 4, 5, 8, 9, 10, 11, 24}; return (uint32_t(m[r() % sizeof m]) << 3) | (r() & 7); }
};

struct SynthAdsp
{
	using Cpu = adsp21xx_device;
	std::vector<uint32_t> prog = std::vector<uint32_t>(0x4000);
	std::vector<uint16_t> data = std::vector<uint16_t>(0x4000);
	std::unique_ptr<Cpu::bus_t> bus = std::make_unique<Cpu::bus_t>();
	std::unique_ptr<Cpu> cpu;

	SynthAdsp()
	{
		Rng r{0x7654321u};
		for (int i = 0; i < Cpu::PAGE_COUNT; i++)
		{
			if (i < 16) bus->ppage[i] = &prog[size_t(i) * Cpu::PAGE_WORDS];
			bus->drpage[i] = bus->dwpage[i] = &data[size_t(i) * Cpu::PAGE_WORDS];
		}
		for (uint16_t &w : data) w = uint16_t(r());
		uint32_t at = 0;
		constexpr uint32_t kRoutines = 24, kFirst = 0x40, kLength = 64;
		for (uint32_t k = 0; k < kRoutines; k++) prog[at++] = 0x1C000Fu | ((kFirst + k * kLength) << 4);   // CALL
		prog[at++] = 0x18000Fu;                                                                          // JUMP 0
		for (uint32_t k = 0; k < kRoutines; k++)
		{
			for (uint32_t i = 0; i < kLength - 1; i++) prog[kFirst + k * kLength + i] = plain(r);
			// a loop: DO UNTIL CE over three instructions
			prog[kFirst + k * kLength + 20] = 0x3C0005u | ((1 + r() % 9) << 4);                              // CNTR = n
			prog[kFirst + k * kLength + 21] = 0x14000Eu | ((kFirst + k * kLength + 24) << 4);
			prog[kFirst + k * kLength + kLength - 1] = 0x0A000Fu;                                             // RTS
		}
		cpu = std::make_unique<Cpu>(bus.get());
		cpu->reset();
	}
	static uint32_t plain(Rng &r)
	{
		static const uint8_t tops[] = {0x10, 0x12, 0x20, 0x22, 0x24, 0x26, 0x28, 0x2a, 0x2c, 0x2e, 0x40, 0x44, 0x48, 0x60, 0x68, 0x70, 0x78, 0xc0, 0xd0, 0xe0, 0xf0};
		const uint32_t top = tops[r() % sizeof tops];
		if (top == 0x10) return 0x100000u | (r() & 0x7fff);
		return (top << 16) | (r() & 0xffff);
	}
};
