#include "worker_runtime.hpp"

// Квадратный корень. Эта программа выполняет только свою операцию.
static bool calculate_operation(Job &j) {
    if (j.x < 0) return false;
    j.value = std::sqrt(j.x);
    return std::isfinite(j.value);
}

int main(int argc, char **argv) {
    WorkerState state{};
    if (!initialize_worker(state, 4, argc, argv)) return 1;
    ::dprintf(STDOUT_FILENO, "[SQRT pid %ld] started\n", static_cast<long>(getpid()));
    for (;;) {
        int signal_number;
        int error = sigwait(&state.signals, &signal_number);
        if (error != 0) {
            errno = error;
            std::perror("sigwait");
            return 2;
        }
        // После сигнала получаем сообщение своего типа из очереди.
        Message m{};
        if (!receive_message(state.queue, m, 4 + 1)) return 2;
        if (m.job.op == 'Q') {
            ::dprintf(STDOUT_FILENO, "[SQRT pid %ld] finished\n", static_cast<long>(getpid()));
            return 0;
        }
        m.job.ok = m.job.op == OP_CODES[4] && calculate_operation(m.job) ? 1 : 0;
        m.job.worker = static_cast<long long>(getpid());
        if (m.job.ok)
            ::dprintf(STDOUT_FILENO, "[SQRT pid %ld] %.12g, %.12g -> %.12g\n",
                      static_cast<long>(getpid()), m.job.x, m.job.y, m.job.value);
        // Возвращаем ответ главной программе и снова ждём сигнал.
        m.type = 100;
        if (!send_message(state.queue, m)) return 2;
    }
}
