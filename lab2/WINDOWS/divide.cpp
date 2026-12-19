#include "worker_runtime.hpp"

// Деление. Функция выполняет арифметику в рабочем потоке.
static bool calculate_operation(Job &j) {
    if (j.y == 0) return false;
    j.value = j.x / j.y;
    return std::isfinite(j.value);
}

DWORD WINAPI divide_worker(LPVOID arg) {
    auto &context = *static_cast<WorkerContext *>(arg);
    std::printf("[DIV tid %lu] started\n", GetCurrentThreadId());
    for (;;) {
        Job j{};
        int state = receive_job(context, j);
        if (state == 0) {
            std::printf("[DIV tid %lu] finished\n", GetCurrentThreadId());
            return 0;
        }
        if (state < 0) return 2;   // Ошибка синхронизации

        j.ok = j.op == OP_CODES[2] && calculate_operation(j) ? 1 : 0;
        if (j.ok) std::printf("[DIV tid %lu] %.12g, %.12g -> %.12g\n",
                              GetCurrentThreadId(), j.x, j.y, j.value);
        if (!publish_job(context, j)) return 2;
    }
}
