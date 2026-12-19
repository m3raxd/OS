#include "worker_runtime.hpp"

// Квадратный корень. Функция выполняет арифметику в рабочем потоке.
static bool calculate_operation(Job &j) {
    if (j.x < 0) return false;
    j.value = std::sqrt(j.x);
    return std::isfinite(j.value);
}

DWORD WINAPI sqrt_worker(LPVOID arg) {
    auto &context = *static_cast<WorkerContext *>(arg);
    std::printf("[SQRT tid %lu] started\n", GetCurrentThreadId());
    for (;;) {
        Job j{};
        int state = receive_job(context, j);
        if (state == 0) {
            std::printf("[SQRT tid %lu] finished\n", GetCurrentThreadId());
            return 0;
        }
        if (state < 0) return 2;   // Ошибка синхронизации

        j.ok = j.op == OP_CODES[4] && calculate_operation(j) ? 1 : 0;
        if (j.ok) std::printf("[SQRT tid %lu] %.12g, %.12g -> %.12g\n",
                              GetCurrentThreadId(), j.x, j.y, j.value);
        if (!publish_job(context, j)) return 2;
    }
}
