// Controller 1 to the cabinet's controls. No xsdk here: tests/pad_test.cpp runs it on the PC.
//
//   left stick            the wheel            right / left trigger   gas / brake
//   D-pad left / right    the wheel as a key; on a selection screen one entry a press (input/wheel_steps.h)
//   RB / LB, D-pad up/down   shift up / down   X Y B   view 1 2 3     A   radio
//   Start   start         Back   coin          Back + Y   test switch Back + X   service credit
//   Back + Start          the menu
#pragma once
#include "input/wheel_steps.h"
#include "machine/midvunit.h"
#include <algorithm>
#include <cmath>

struct Pad
{
	enum : uint16_t { Up = 1, Down = 2, Left = 4, Right = 8, Start = 0x10, Back = 0x20, LB = 0x100, RB = 0x200, A = 0x1000, B = 0x2000, X = 0x4000, Y = 0x8000 };
	uint16_t buttons = 0;
	int16_t lx = 0;
	uint8_t lt = 0, rt = 0;
};
struct PadSettings { int deadzone = 15; bool smooth = true, invert = false; };

class PadMap
{
public:
	bool menu = false;   // Back + Start was pressed (the caller clears it)

	void update(const Pad &p, const PadSettings &s, const WheelChoice &choice, MachineInputs &in)
	{
		const uint16_t pressed = uint16_t(p.buttons & ~m_held), released = uint16_t(m_held & ~p.buttons);
		m_held = p.buttons;
		in.in0 = 0xffff;
		in.in1 = 0x007f;
		const bool back = (p.buttons & Pad::Back) != 0;
		if (pressed & Pad::Back) m_chord = false;
		if (back && (p.buttons & ~Pad::Back)) m_chord = true;
		if (back && (p.buttons & Pad::Start) && (pressed & (Pad::Back | Pad::Start))) menu = true;
		if ((released & Pad::Back) && !m_chord) m_coin = kCoinFrames;
		if (m_coin > 0) { m_coin--; in.in0 &= ~in0bit::COIN1; }
		const uint16_t b = back ? uint16_t(0) : p.buttons, hit = back ? uint16_t(0) : pressed;   // (Back is a modifier)
		if (back && (p.buttons & Pad::Y)) in.in0 &= ~in0bit::TEST;
		if (back && (p.buttons & Pad::X)) in.in0 &= ~in0bit::SERVICE;
		if (b & Pad::Start) in.in0 &= ~in0bit::START;
		if (b & Pad::X) in.in1 &= ~in1bit::VIEW1;
		if (b & Pad::Y) in.in1 &= ~in1bit::VIEW2;
		if (b & Pad::B) in.in1 &= ~in1bit::VIEW3;
		if (b & Pad::A) in.in1 &= ~in1bit::RADIO;
		if (hit & (Pad::RB | Pad::Up)) m_gear = std::min(4, m_gear + 1);
		if (hit & (Pad::LB | Pad::Down)) m_gear = std::max(1, m_gear - 1);
		in.gear = m_gear;
		in.accel = back ? 0 : trigger(p.rt);
		in.brake = back ? 0 : trigger(p.lt);

		const float stick = back ? 0.0f : axis(p.lx, s);
		const bool left = b & Pad::Left, right = b & Pad::Right;
		float wheel = stick, held;
		if (m_steps.update(choice, left, right, stick, held)) { wheel = held; m_key = 0; }
		else if (!choice.up && left != right) { m_key += ((right ? 1.0f : -1.0f) - m_key) * 0.12f; wheel = m_key; }
		else m_key *= 0.6f;
		in.wheel = uint8_t(std::clamp(128.0f + wheel * 112.0f, 16.0f, 240.0f) + 0.5f);
	}

	static float axis(int16_t v, const PadSettings &s)
	{
		const float x = float(v) / 32767.0f, dead = float(s.deadzone) / 100.0f, mag = std::fabs(x);
		if (mag <= dead) return 0.0f;
		float out = std::min(1.0f, (mag - dead) / (1.0f - dead));
		if (s.smooth) out = 0.5f * out + 0.5f * out * out * out;
		if (s.invert) out = -out;
		return x < 0 ? -out : out;
	}

private:
	static constexpr int kCoinFrames = 5;
	static uint8_t trigger(uint8_t v) { return v <= 8 ? 0 : uint8_t((v - 8) * 255 / 247); }
	uint16_t m_held = 0xffff;   // (what is held at the start is not a press)
	bool m_chord = true;
	int m_coin = 0, m_gear = 1;
	float m_key = 0;
	WheelSteps m_steps;
};
