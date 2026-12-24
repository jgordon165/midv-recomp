// The machine as the console runs it. The recompiler's run (tools/recomp_game.cpp) uses the same: blocks are cut at the
// hooks a setting installs, so a module fits the settings it was made with.
#pragma once
#include "machine/midvunit.h"

struct MidvGame { const char *version, *zip, *name; };
constexpr MidvGame kMidvGames[] = {
	{"4.5", "crusnusa.zip", "Cruis'n USA"},
	{"world-2.5", "crusnwld.zip", "Cruis'n World"},
	{"offroad-1.63", "offroadc.zip", "Off Road Challenge"},
};

// after load_roms: everything the program is started with (main_win.cpp's order: patches, reset, then the schedule)
inline void midv_start(MidVUnit &m)
{
	const bool usa = !m.is_world() && !m.is_offroad();
	m.rom_patches.cruise_leg_rate = usa;
	m.reset();
	// the native schedule: the program runs from vblank to vblank without time slices, its waits skipped
	m.steady_cadence = m.is_offroad() ? (m.native_schedule_ready() ? 3 : 0) : m.is_world() || m.usa_label("MWAIT0") ? 3 : 1;
	m.steady_budget_ms = 0;
	m.inputs.dsw = m.is_world() ? 0xf9ec : m.is_offroad() ? 0xfffd : 0xf9bf;   // no link, USA coinage (MAME's defaults)
	m.load_default_nvram();
}
