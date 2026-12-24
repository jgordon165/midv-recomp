// The few names of the Windows API that the shared machine code (src/) uses, for hosts without it: the Xbox 360 and the
// Linux builds of the checks. On the include path only there, so the files in src/ stay as upstream has them.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <ctime>

using HWND = void *;
using DWORD = uint32_t;
union LARGE_INTEGER { int64_t QuadPart; };

inline int QueryPerformanceFrequency(LARGE_INTEGER *f) { f->QuadPart = 1000000000; return 1; }
inline int QueryPerformanceCounter(LARGE_INTEGER *c)
{
	c->QuadPart = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
	return 1;
}

// (MIDV_NO_WINDOWS_MEMORY: xsdk/kernel.h has names of its own for the rest)
#ifndef MIDV_NO_WINDOWS_MEMORY
// The translators' code buffer. Their x86 code is never run on these hosts (the cores interpret, or run the recompiled
// blocks linked into the program), so plain memory is enough.
constexpr DWORD MEM_COMMIT = 0x1000, MEM_RESERVE = 0x2000, MEM_RELEASE = 0x8000, PAGE_READWRITE = 4, PAGE_EXECUTE_READWRITE = 0x40;
inline void *VirtualAlloc(void *, size_t n, DWORD, DWORD) { return std::calloc(1, n); }
inline int VirtualFree(void *p, size_t, DWORD) { std::free(p); return 1; }
inline void *GetCurrentProcess() { return nullptr; }
inline int FlushInstructionCache(void *, const void *, size_t) { return 1; }

// Cruis'n World's and Off Road Challenge's clock chip
struct SYSTEMTIME { uint16_t wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; };
inline void GetLocalTime(SYSTEMTIME *t)
{
	const std::time_t now = std::time(nullptr);
	const std::tm *l = std::localtime(&now);
	*t = SYSTEMTIME{};
	if (!l) { t->wYear = 1996; t->wMonth = t->wDay = 1; return; }
	t->wYear = uint16_t(l->tm_year + 1900); t->wMonth = uint16_t(l->tm_mon + 1); t->wDayOfWeek = uint16_t(l->tm_wday); t->wDay = uint16_t(l->tm_mday);
	t->wHour = uint16_t(l->tm_hour); t->wMinute = uint16_t(l->tm_min); t->wSecond = uint16_t(l->tm_sec);
}
#endif
