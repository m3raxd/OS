#include "worker_runtime.hpp"

// Умножение. Функция выполняет арифметику в рабочем потоке.
static bool calculate_operation(Job &j) {
    j.value = j.x * j.y;
    return std::isfinite(j.value);
}

DWORD WINAPI multiply_worker(LPVOID arg) {
    auto &context = *static_cast<WorkerContext *>(arg);
    std::printf("[MUL tid %lu] started\n", GetCurrentThreadId());
    for (;;) {
        Job j{};
        int state = receive_job(context, j);
        if (state == 0) {
            std::printf("[MUL tid %lu] finished\n", GetCurrentThreadId());
            return 0;
        }
        if (state < 0) return 2;   // Ошибка синхронизации

        j.ok = j.op == OP_CODES[3] && calculate_operation(j) ? 1 : 0;
        if (j.ok) std::printf("[MUL tid %lu] %.12g, %.12g -> %.12g\n",
                              GetCurrentThreadId(), j.x, j.y, j.value);
        if (!publish_job(context, j)) return 2;
    }
}
