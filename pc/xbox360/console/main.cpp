// The V-Unit games on the Xbox 360 (../README.md): the shared machine (../../src/machine) with this as its host.
//
// Threads: the machine (both renderers' work too, for now: the CPU draws the picture) on hardware thread 0, the sound
// board's DSP on 2 (src/machine/dcs_worker.cpp), the audio driver's feeder on 4.
//
// Files beside default.xex (game:\, the current directory):
//   roms/<set>.zip         your MAME ROM set
//   save/<version>.nv      the cabinet's CMOS         save/settings.bin   the menu's settings
//   dashboard.txt          optional: the .xex SAVE AND QUIT starts
//   default.log            the log
#define MIDV_NO_WINDOWS_MEMORY
#include "../machine_setup.h"
#include "pad.h"
#include "video_xenos.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <vector>

#include "xsdk/audio.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/thread.h"
#include "xsdk/xam.h"

#ifndef MIDV_X360_VERSION
#define MIDV_X360_VERSION "dev"
#endif

// where dcs_worker.cpp puts its thread
void midv_place_sound_thread() { xsdk_thread_move(2); }

namespace {
constexpr uint32_t kWhite = 0xFFEBEBEB, kGold = 0xFFFFC846, kGrey = 0xFF9A9AA0, kBlack = 0xFF000000, kMenu = 0xFF10121A;

using Clock = std::chrono::steady_clock;
double now_ms() { return std::chrono::duration<double, std::milli>(Clock::now().time_since_epoch()).count(); }
void sleep_ms(double ms) { if (ms > 0) std::this_thread::sleep_for(std::chrono::microseconds(int64_t(ms * 1000))); }

// ---- settings: one byte each, in this order; new ones go at the end
struct Settings { uint8_t volume = 100, sharp = 0, square = 0, smooth = 1, invert = 0, deadzone = 15, info = 0; } g_set;
void load_settings()
{
	if (FILE *f = std::fopen("save/settings.bin", "rb")) { std::fread(&g_set, 1, sizeof g_set, f); std::fclose(f); }
	g_set.volume = std::min<uint8_t>(g_set.volume, 100);
	g_set.deadzone = std::min<uint8_t>(g_set.deadzone, 50);
}
void save_settings()
{
	if (FILE *f = std::fopen("save/settings.bin", "wb")) { std::fwrite(&g_set, 1, sizeof g_set, f); std::fclose(f); }
}

// ---- sound: the machine's blocks (31,250 Hz) go into a ring, the driver's thread steps them to 48 kHz. The step
// follows how full the ring is by up to 0.5 %, as the machine's clock and the console's are not the same.
class Sound
{
public:
	std::atomic<uint32_t> starved{0};
	bool open()
	{
		const NTSTATUS st = xsdk_audio_open(0);
		if (!NT_SUCCESS(st)) { xsdk_log_write("audio: xsdk_audio_open failed: 0x%08X", unsigned(st)); return false; }
		m_open = true;
		m_thread = std::thread([this] { feed(); });
		return true;
	}
	void close()
	{
		if (!m_open) return;
		m_stop = true;
		xsdk_audio_close();   // (wakes the thread)
		if (m_thread.joinable()) m_thread.join();
		m_open = false;
	}
	void push(const int16_t *b, int n, double rate)
	{
		m_rate.store(float(rate), std::memory_order_relaxed);
		uint32_t h = m_head.load(std::memory_order_relaxed);
		const uint32_t t = m_tail.load(std::memory_order_acquire);
		for (int i = 0; i < n && h - t < kSize; i++) m_ring[h++ & (kSize - 1)] = b[i];
		m_head.store(h, std::memory_order_release);
	}
	void set_paused(bool p) { m_paused = p; }

private:
	static constexpr uint32_t kSize = 16384, kWant = 2600;   // (the ring kept about 80 ms full)
	void feed()
	{
		xsdk_thread_move(4);
		double pos = 0;
		float last = 0;
		bool filling = true;
		while (!m_stop)
		{
			float *out = nullptr;
			const NTSTATUS st = xsdk_audio_next_frame(100, &out);
			if (st == STATUS_IO_TIMEOUT) continue;
			if (!NT_SUCCESS(st) || !out) break;
			std::memset(out, 0, sizeof(float) * XSDK_AUDIO_FRAME_FLOATS);   // (all six channels: slots are used again)
			float *const left = out + int(XSDK_AUDIO_FRONT_LEFT) * int(XSDK_AUDIO_FRAME_SAMPLES), *const right = out + int(XSDK_AUDIO_FRONT_RIGHT) * int(XSDK_AUDIO_FRAME_SAMPLES);
			const float gain = float(g_set.volume) / 100.0f / 32768.0f;
			uint32_t t = m_tail.load(std::memory_order_relaxed);
			const uint32_t have = m_head.load(std::memory_order_acquire) - t;
			if (filling && have >= kWant) filling = false;
			const double lean = std::clamp((double(have) - kWant) / kWant, -1.0, 1.0) * 0.005;
			const double step = double(m_rate.load(std::memory_order_relaxed)) / double(XSDK_AUDIO_RATE_HZ) * (1.0 + lean);
			for (int i = 0; i < XSDK_AUDIO_FRAME_SAMPLES; i++)
			{
				if (!filling && !m_paused && uint32_t(pos) + 2 < have)
				{
					const uint32_t k = uint32_t(pos);
					const float a = m_ring[(t + k) & (kSize - 1)], b = m_ring[(t + k + 1) & (kSize - 1)];
					last = a + (b - a) * float(pos - k);
					pos += step;
				}
				else
				{
					if (!filling && !m_paused) { filling = true; starved++; }
					last *= 0.995f;   // (no step in the output when the machine is late)
				}
				left[i] = right[i] = last * gain;
			}
			const uint32_t used = std::min(uint32_t(pos), have);
			pos -= used;
			m_tail.store(t + used, std::memory_order_release);
			xsdk_audio_queue_frame();
		}
	}
	int16_t m_ring[kSize] = {};
	std::atomic<uint32_t> m_head{0}, m_tail{0};
	std::atomic<float> m_rate{31250.0f};
	std::atomic<bool> m_stop{false}, m_paused{false};
	std::thread m_thread;
	bool m_open = false;
} g_sound;

bool read_pad(Pad &p)
{
	INPUT_STATE s = {};
	p = Pad();
	if (XamInputGetState(0, 0, &s) != ERROR_SUCCESS) return false;
	p.buttons = s.gamepad.buttons; p.lx = s.gamepad.thumb_lx; p.lt = s.gamepad.left_trigger; p.rt = s.gamepad.right_trigger;
	return true;
}
bool exists(const std::string &path) { struct stat st; return stat(path.c_str(), &st) == 0; }

// ---- what is on screen before a game runs
struct Buttons   // presses since the last look
{
	uint16_t held = 0xffff;
	uint16_t take() { Pad p; read_pad(p); const uint16_t hit = uint16_t(p.buttons & ~held); held = p.buttons; return hit; }
};
bool quit_chord(const Buttons &b) { return (b.held & (Pad::Back | Pad::Start)) == (Pad::Back | Pad::Start) && b.held != 0xffff; }

void loading(const char *name, const char *what)
{
	if (!x360_video_begin()) return;
	x360_video_text(120, 260, 3, kGold, name);
	x360_video_text(120, 330, 2, kWhite, what);
	x360_video_end(kMenu);
}

// the game to run: the one this .xex was recompiled for, or one whose ROM set is there; nullptr: quit
const MidvGame *choose_game()
{
	Buttons buttons;
	int at = 0;
	for (;;)
	{
		std::vector<const MidvGame *> found;
		for (const MidvGame &g : kMidvGames)
		{
#ifdef MIDV_VERSION
			if (std::strcmp(g.version, MIDV_VERSION) != 0) continue;
#endif
			if (exists(std::string("roms/") + g.zip)) found.push_back(&g);
		}
		if (found.size() == 1) return found[0];
		at = std::min(at, std::max(0, int(found.size()) - 1));
		const uint16_t hit = buttons.take();
		if (quit_chord(buttons)) return nullptr;
		if (hit & Pad::Up) at = std::max(0, at - 1);
		if (hit & Pad::Down) at = std::min(std::max(0, int(found.size()) - 1), at + 1);
		if ((hit & (Pad::A | Pad::Start)) && !found.empty()) return found[size_t(at)];
		if (!x360_video_begin()) { sleep_ms(16); continue; }
		x360_video_text(120, 160, 3, kGold, "MIDV RECOMP");
		if (found.empty())
		{
			x360_video_text(120, 240, 2, kWhite, "No ROM set found.");
			x360_video_text(120, 290, 1, kWhite, "Put your own MAME set into roms/ beside default.xex:");
			int y = 316;
			for (const MidvGame &g : kMidvGames)
			{
#ifdef MIDV_VERSION
				if (std::strcmp(g.version, MIDV_VERSION) != 0) continue;
#endif
				char line[96];
				std::snprintf(line, sizeof line, "%s   (%s, version %s)", g.zip, g.name, g.version);
				x360_video_text(150, y, 1, kWhite, line);
				y += 24;
			}
		}
		for (size_t i = 0; i < found.size(); i++) x360_video_text(120, 240 + int(i) * 40, 2, int(i) == at ? kGold : kWhite, found[i]->name);
		x360_video_text(120, 560, 1, kGrey, "A: start      Back + Start: quit");
		x360_video_end(kMenu);
	}
}

// a problem, until Back + Start
void show_problem(const char *name, const std::string &what)
{
	xsdk_log_write("start: %s: %s", name, what.c_str());
	Buttons buttons;
	for (;;)
	{
		buttons.take();
		if (quit_chord(buttons)) return;
		if (!x360_video_begin()) { sleep_ms(16); continue; }
		x360_video_text(120, 220, 3, kGold, name);
		x360_video_text(120, 290, 1, kWhite, what.c_str());
		x360_video_text(120, 560, 1, kGrey, "Back + Start: quit");
		x360_video_end(kMenu);
	}
}

// ---- the menu; true: quit
bool run_menu(const char *name)
{
	enum { Resume, Volume, Picture, Shape, Steering, Invert, Dead, Info, Quit, Count };
	Buttons buttons;
	int at = Resume;
	bool quit = false;
	g_sound.set_paused(true);
	for (;;)
	{
		const uint16_t hit = buttons.take();
		if (hit & Pad::Up) at = (at + Count - 1) % Count;
		if (hit & Pad::Down) at = (at + 1) % Count;
		const int dir = (hit & (Pad::Right | Pad::A)) ? 1 : (hit & Pad::Left) ? -1 : 0;
		if ((hit & Pad::A) && at == Quit) { quit = true; break; }
		if (((hit & Pad::A) && at == Resume) || (hit & (Pad::B | Pad::Start))) break;
		if (dir) switch (at)
		{
		case Volume: g_set.volume = uint8_t(std::clamp(int(g_set.volume) + dir * 10, 0, 100)); break;
		case Picture: g_set.sharp ^= 1; break;
		case Shape: g_set.square ^= 1; break;
		case Steering: g_set.smooth ^= 1; break;
		case Invert: g_set.invert ^= 1; break;
		case Dead: g_set.deadzone = uint8_t(std::clamp(int(g_set.deadzone) + dir * 5, 0, 50)); break;
		case Info: g_set.info ^= 1; break;
		default: break;
		}
		if (!x360_video_begin()) { sleep_ms(16); continue; }
		char line[Count][48];
		std::snprintf(line[Resume], 48, "RESUME");
		std::snprintf(line[Volume], 48, "VOLUME: %d%%", g_set.volume);
		std::snprintf(line[Picture], 48, "PICTURE: %s", g_set.sharp ? "SHARP" : "SMOOTH");
		std::snprintf(line[Shape], 48, "SHAPE: %s", g_set.square ? "SQUARE PIXELS" : "ARCADE 4:3");
		std::snprintf(line[Steering], 48, "STEERING: %s", g_set.smooth ? "SMOOTH" : "DIRECT");
		std::snprintf(line[Invert], 48, "STEERING INVERTED: %s", g_set.invert ? "YES" : "NO");
		std::snprintf(line[Dead], 48, "STICK DEAD ZONE: %d%%", g_set.deadzone);
		std::snprintf(line[Info], 48, "SPEED INFO: %s", g_set.info ? "ON" : "OFF");
		std::snprintf(line[Quit], 48, "SAVE AND QUIT");
		x360_video_text(330, 90, 3, kGold, name);
		x360_video_text(330, 132, 1, kGrey, "Xbox 360 " MIDV_X360_VERSION);
		for (int i = 0; i < Count; i++) x360_video_text(330, 180 + i * 36, 2, i == at ? kGold : kWhite, line[i]);
		x360_video_text(330, 620, 1, kGrey, "D-pad: choose and change   A: select   B or Start: back to the game");
		x360_video_end(kMenu);
	}
	g_sound.set_paused(false);
	save_settings();
	return quit;
}

void play(const MidvGame &game)
{
	loading(game.name, "Loading the ROM set...");
	auto m = std::make_unique<MidVUnit>();
	std::string err;
	if (!m->load_roms(std::string("roms/") + game.zip, game.version, err)) { show_problem(game.name, err); return; }
	tms320c3x_device &cpu = m->cpu_debug();
	adsp21xx_device &dsp = m->dcs()->cpu_debug();
	cpu.jit_enabled = cpu.jit_static = dsp.jit_enabled = dsp.jit_static = true;   // recompiled blocks; what has none is interpreted
	const bool recompiled = c3x_recomp_sets() != nullptr;
	if (!recompiled) cpu.jit_enabled = dsp.jit_enabled = false;                   // (the build without ROMs)
	m->dcs_thread = 1;
	m->on_audio = [](const int16_t *b, int n, double rate) { g_sound.push(b, n, rate); };
	midv_start(*m);
	const std::string nv = std::string("save/") + game.version + ".nv";
	if (!m->load_nvram(nv)) xsdk_log_write("start: no %s yet: the factory settings", nv.c_str());
	xsdk_log_write("start: %s %s, %s, schedule %d, %.2f Hz", game.name, game.version, recompiled ? "recompiled" : "INTERPRETED (built without ROMs: slow)",
	               m->steady_cadence, m->refresh_hz());

	PadMap map;
	const double frame_ms = 1000.0 / m->refresh_hz();
	double due = now_ms(), since = due, emulate = 0, draw = 0, worst = 0;
	uint32_t frames = 0, shown = 0, dropped = 0;
	char info[96] = "";
	bool connected = true;
	for (;;)
	{
		Pad pad;
		connected = read_pad(pad);
		PadSettings ps;
		ps.deadzone = g_set.deadzone; ps.smooth = g_set.smooth != 0; ps.invert = g_set.invert != 0;
		map.update(pad, ps, m->wheel_choice(), m->inputs);
		if (map.menu)
		{
			map.menu = false;
			m->save_nvram(nv);
			if (run_menu(game.name)) break;
			due = now_ms();
		}
		const double t0 = now_ms();
		const bool changed = m->run_frame();
		const double t1 = now_ms();
		emulate += t1 - t0;
		worst = std::max(worst, t1 - t0);
		frames++;
		if ((changed || !connected) && x360_video_begin())
		{
			const uint32_t w = uint32_t(m->screen_w()), h = uint32_t(m->screen_h());
			x360_video_screen(m->frame_rgba(), w, h, MidVUnit::FRAME_STRIDE, !g_set.sharp, g_set.square ? float(w) / float(h) : 4.0f / 3.0f);
			if (g_set.info) x360_video_text(40, 24, 1, kGold, info);
			if (!connected) x360_video_text(40, 660, 1, kGold, "Connect controller 1 to continue.");
			x360_video_end(kBlack);
			shown++;
		}
		const double t2 = now_ms();
		draw += t2 - t1;
		due += frame_ms;
		if (t2 < due) sleep_ms(due - t2);
		else if (t2 - due > 4 * frame_ms) { dropped += uint32_t((t2 - due) / frame_ms); due = t2; }   // (too slow, or a stall: the game slows down)
		if (t2 - since >= 2000)
		{
			const double s = (t2 - since) / 1000.0;
			const double speed = 100.0 * frames / s / m->refresh_hz();
			std::snprintf(info, sizeof info, "%.0f%% speed  %.1f shown/s  CPU %.1f ms a refresh", speed, shown / s, emulate / frames);
			xsdk_log_write("perf: %.1f%% speed, %.1f pictures/s, machine %.2f ms a refresh (worst %.1f, the board has %.2f), picture and wait %.2f ms, %u refreshes dropped, "
			               "sound ran dry %u times; code without a block: %llu places, sound program %llu instructions; watchdog %llu",
			               speed, shown / s, emulate / frames, worst, frame_ms, draw / frames, unsigned(dropped), unsigned(g_sound.starved.exchange(0)),
			               (unsigned long long)cpu.recomp_late, (unsigned long long)dsp.jit_interpreted, (unsigned long long)m->watchdog_resets);
			since = t2; emulate = draw = worst = 0; frames = shown = dropped = 0;
		}
	}
	m->save_nvram(nv);
	for (uint32_t i = 0; i < cpu.recomp_late_pcs; i++) xsdk_log_write("end: no block at %06X", unsigned(cpu.recomp_late_pc[i]));
	g_sound.set_paused(true);
}
}

int main()
{
	xsdk_thread_move(0);
	xsdk_log_write("midv: Xbox 360 %s, built %s", MIDV_X360_VERSION, __DATE__);
	mkdir("save", 0777);
	load_settings();
	uint32_t w = 0, h = 0;
	if (!x360_video_open(&w, &h)) { x360_video_close(); return 1; }
	g_sound.open();
	if (const MidvGame *game = choose_game())
	{
		try { play(*game); }
		catch (const std::exception &e) { show_problem(game->name, std::string("stopped: ") + e.what()); }
	}
	save_settings();
	g_sound.close();
	x360_video_close();
	if (FILE *f = std::fopen("dashboard.txt", "rb"))
	{
		char path[512] = "";
		if (!std::fgets(path, sizeof path, f)) path[0] = 0;
		std::fclose(f);
		for (size_t n = std::strlen(path); n && (path[n - 1] == '\n' || path[n - 1] == '\r' || path[n - 1] == ' ');) path[--n] = 0;
		if (path[0]) { xsdk_log_write("midv: back to %s", path); xsdk_launch(path, NULL, 0); }   // (returns only if it can't)
	}
	return 0;
}
