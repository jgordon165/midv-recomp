// Writes the synthetic programs as recompiled C++: synth_gen <path>
#include "synthetic.h"
#include <cstdio>
#include <string>
int main(int argc, char **argv)
{
	if (argc < 2) return 2;
	SynthC31 a;
	a.cpu->jit_enabled = false;
	a.cpu->recomp_collect = true;
	a.cpu->run(1);
	a.cpu->recomp_follow();
	if (!a.cpu->recomp_write(argv[1], "synthetic", 2)) return 1;
	SynthAdsp b;
	b.cpu->jit_enabled = false;
	b.cpu->recomp_collect = true;
	b.cpu->recomp_follow();
	return b.cpu->recomp_write((std::string(argv[1]) + "_dcs").c_str(), "synthetic", 1) ? 0 : 1;
}
