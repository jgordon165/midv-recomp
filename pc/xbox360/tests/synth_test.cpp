// The recompiled synthetic programs (synth_gen, linked in) against the interpreter: after every time slice the
// registers, the program counter, the cycles left and at the end all of the memory must be the same.
#include "synthetic.h"
#include <cstdio>
#include <cstdlib>

int main()
{
	int bad = 0;
	Rng len{0x99999u};
	{
		SynthC31 ref, rec;
		ref.cpu->jit_enabled = false;
		rec.cpu->jit_enabled = rec.cpu->jit_static = true;
		rec.cpu->jit_stats = true;
		for (int i = 0; i < 40000 && !bad; i++)
		{
			const int n = 1 + int(len() % 300), ran = ref.cpu->run(n), ran2 = rec.cpu->run(n);
			SynthC31::Cpu::State s, t;
			ref.cpu->save_state(s); rec.cpu->save_state(t);
			bool same = ran == ran2 && s.pc == t.pc && s.icount == t.icount && s.bkmask == t.bkmask;
			int reg = -1;
			for (int r = 0; r < 28; r++) if (s.r[r].i32[0] != t.r[r].i32[0] || (r < 8 && (s.r[r].i32[1] & 0xff) != (t.r[r].i32[1] & 0xff))) { same = false; if (reg < 0) reg = r; }
			if (!same) { std::printf("c31: slice %d differs: pc %06X / %06X, ran %d / %d, register %d\n", i, unsigned(s.pc), unsigned(t.pc), ran, ran2, reg); bad = 1; }
		}
		if (ref.data != rec.data) { std::printf("c31: the memory differs\n"); bad = 1; }
		uint64_t interp = 0;
		for (uint64_t v : rec.cpu->jit_interp) interp += v;
		std::printf("c31: %llu blocks from the recompiled program ran, %llu instructions interpreted\n", (unsigned long long)rec.cpu->jit_blocks_run, (unsigned long long)interp);
		std::printf("c31: interpreted by reason %llu %llu %llu %llu %llu %llu; first addresses without a block:", (unsigned long long)rec.cpu->jit_interp[0], (unsigned long long)rec.cpu->jit_interp[1], (unsigned long long)rec.cpu->jit_interp[2], (unsigned long long)rec.cpu->jit_interp[3], (unsigned long long)rec.cpu->jit_interp[4], (unsigned long long)rec.cpu->jit_interp[5]);
		for (uint32_t i = 0; i < rec.cpu->recomp_late_pcs; i++) std::printf(" %X", unsigned(rec.cpu->recomp_late_pc[i]));
		std::printf("\n");
		if (rec.cpu->jit_blocks_run < 100000 || interp > rec.cpu->jit_blocks_run / 20)   // (random stores reach its stack: now and then it wanders through empty memory)
		    { std::printf("c31: the recompiled program was not used\n"); bad = 1; }
	}
	{
		SynthAdsp ref, rec;
		ref.cpu->jit_enabled = false;
		rec.cpu->jit_enabled = rec.cpu->jit_static = true;
		for (int i = 0; i < 40000 && !(bad & 2); i++)
		{
			const int n = 1 + int(len() % 300);
			ref.cpu->run(n); rec.cpu->run(n);
			bool same = ref.cpu->pc() == rec.cpu->pc() && ref.cpu->icount() == rec.cpu->icount();
			for (int r = 0; r < 8; r++) same = same && ref.cpu->ireg(r) == rec.cpu->ireg(r) && ref.cpu->mreg(r) == rec.cpu->mreg(r) && ref.cpu->lreg(r) == rec.cpu->lreg(r);
			if (!same) { std::printf("adsp: slice %d differs: pc %04X / %04X\n", i, unsigned(ref.cpu->pc()), unsigned(rec.cpu->pc())); bad |= 2; }
		}
		if (ref.data != rec.data || ref.prog != rec.prog) { std::printf("adsp: the memory differs\n"); bad = 1; }
		std::printf("adsp: %llu blocks and %llu parts taken from the recompiled program, %llu instructions interpreted\n", (unsigned long long)rec.cpu->recomp_used, (unsigned long long)rec.cpu->recomp_parts, (unsigned long long)rec.cpu->jit_interpreted);
		if (!rec.cpu->recomp_used || rec.cpu->jit_interpreted > 10000) { std::printf("adsp: the recompiled program was not used\n"); bad = 1; }
	}
	std::printf("%s\n", bad ? "DIFFERENT" : "the same");
	return bad;
}
