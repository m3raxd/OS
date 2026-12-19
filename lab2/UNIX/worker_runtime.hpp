#pragma once
#include "ipc.hpp"
#include <climits>
#include <cstdlib>
#include <csignal>
#include <unistd.h>

struct WorkerState {
    int queue = -1;
    sigset_t signals{};
};

// Получаем идентификатор очереди и готовим ожидание SIGUSR1.
inline bool initialize_worker(WorkerState &state, int index, int argc, char **argv) {
    if (argc != 2 || index < 0 || index >= WORKERS) {
        std::fputs("Usage: worker <queue_id>\n", stderr);
        return false;
    }
    char *end = nullptr;
    errno = 0;
    long id = std::strtol(argv[1], &end, 10);
    if (errno || !end || *end || end == argv[1] || id < 0 || id > INT_MAX) return false;
    state.queue = static_cast<int>(id);
    // Главная программа блокирует сигнал до exec. Маска наследуется дочерним процессом.
    sigemptyset(&state.signals);
    sigaddset(&state.signals, SIGUSR1);
    if (sigprocmask(SIG_BLOCK, &state.signals, nullptr) < 0) {
        std::perror("sigprocmask"); return false;
    }
    return true;
}
