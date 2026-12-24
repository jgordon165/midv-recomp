#include "../console/pad.h"
#include <cstdio>
#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); bad = 1; } } while (0)
int main()
{
	int bad = 0;
	PadMap map; PadSettings s; WheelChoice none; MachineInputs in; Pad p;
	map.update(p, s, none, in);
	CHECK(in.in0 == 0xffff && in.in1 == 0x7f && in.wheel == 128 && in.gear == 1 && !in.accel && !in.brake);
	p.rt = 255; p.lx = 32767; map.update(p, s, none, in);
	CHECK(in.accel == 255 && in.wheel == 240);
	p.lx = -32768; map.update(p, s, none, in); CHECK(in.wheel == 16);
	p.lx = 3000; map.update(p, s, none, in); CHECK(in.wheel == 128);
	p = Pad(); p.buttons = Pad::RB; map.update(p, s, none, in); map.update(p, s, none, in); CHECK(in.gear == 2);
	p.buttons = Pad::Back; map.update(p, s, none, in); CHECK(in.in0 == 0xffff);
	p.buttons = 0; map.update(p, s, none, in); CHECK(!(in.in0 & in0bit::COIN1));   // a coin when Back is let go
	for (int i = 0; i < 6; i++) map.update(p, s, none, in);
	CHECK(in.in0 == 0xffff);
	p.buttons = Pad::Back | Pad::Start; map.update(p, s, none, in); CHECK(map.menu && in.in0 == 0xffff);
	p.buttons = 0; map.update(p, s, none, in); CHECK(in.in0 == 0xffff);             // ...but none after a chord
	std::printf("pad: %s\n", bad ? "WRONG" : "ok");
	return bad;
}
