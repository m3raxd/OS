#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "solver.hpp"

// Структура размещается в памяти, отображённой из временного файла.
struct Shared { Job slots[WORKERS]; };

inline void win_error(const char *where) {
    std::fprintf(stderr, "%s failed (Win32 error %lu)\n", where, GetLastError());
}

// Мьютекс защищает чтение и запись общей структуры.
inline bool lock_shared(HANDLE mutex) {
    DWORD r = WaitForSingleObject(mutex, INFINITE);
    if (r == WAIT_OBJECT_0) return true;
    if (r == WAIT_ABANDONED) ReleaseMutex(mutex);
    return false;
}
