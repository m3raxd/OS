#pragma once
#include "win_ipc.hpp"

// У каждого потока своя ячейка и пара событий.
struct WorkerContext {
    int index;
    Shared *shared;
    HANDLE mutex, start, done, stop;
};

// Возвращает 1 для задания, 0 для остановки и -1 при ошибке.
inline int receive_job(WorkerContext &c, Job &j) {
    HANDLE waits[] = {c.stop, c.start};
    DWORD r = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
    if (r == WAIT_OBJECT_0) return 0;
    if (r != WAIT_OBJECT_0 + 1 || !lock_shared(c.mutex)) return -1;
    j = c.shared->slots[c.index];
    return ReleaseMutex(c.mutex) ? 1 : -1;
}

inline bool publish_job(WorkerContext &c, Job &j) {
    j.worker = static_cast<long long>(GetCurrentThreadId());
    if (!lock_shared(c.mutex)) return false;
    c.shared->slots[c.index] = j;
    if (!ReleaseMutex(c.mutex)) return false;
    return SetEvent(c.done) != FALSE;
}

DWORD WINAPI add_worker(LPVOID);
DWORD WINAPI subtract_worker(LPVOID);
DWORD WINAPI divide_worker(LPVOID);
DWORD WINAPI multiply_worker(LPVOID);
DWORD WINAPI sqrt_worker(LPVOID);
