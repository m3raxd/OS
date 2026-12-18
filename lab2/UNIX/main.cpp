#include "solver.hpp"
#include <cerrno>
#include <cstdlib>
#include <csignal>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

// Формат сообщения System V. type — положительный тип, job — полезные данные.
struct Message { long type; Job job; };
// Идентификатор очереди сообщений.
static int queue_id = -1;
// PID дочерних процессов, созданных один раз при запуске.
static pid_t children[WORKERS]{};
// PID главного процесса нужен для безопасной очистки ресурсов.
static pid_t owner;
// Набор сигналов, которых ждут рабочие процессы.
static sigset_t wake_set;

// Отправляем сообщение в очередь. При прерывании системного вызова повторяем его.
static bool send_message(const Message &m) {
    int r;
    do { r = msgsnd(queue_id, &m, sizeof(m.job), 0); } while (r < 0 && errno == EINTR);
    if (r < 0) { std::perror("msgsnd"); return false; }
    return true;
}
// Получаем сообщение заданного типа, при необходимости ожидая его.
static bool receive_message(Message &m, long type) {
    ssize_t r;
    do { r = msgrcv(queue_id, &m, sizeof(m.job), type, 0); } while (r < 0 && errno == EINTR);
    if (r < 0) { std::perror("msgrcv"); return false; }
    return true;
}
// При выходе главный процесс завершает оставшихся рабочих и удаляет очередь.
static void cleanup() {
    // Дочерние процессы не должны удалять общие ресурсы.
    if (getpid() != owner) return;
    for (pid_t p : children) if (p > 0) kill(p, SIGTERM);
    for (pid_t &p : children) if (p > 0) {
        while (waitpid(p, nullptr, 0) < 0 && errno == EINTR) {}
        p = 0;
    }
    if (queue_id >= 0) { msgctl(queue_id, IPC_RMID, nullptr); queue_id = -1; }
}
// Рабочий процесс ждёт сигнал, выполняет задание и снова ждёт.
static void worker_loop(int index) {
    for (;;) {
        int sig = 0;
        // Блокирующее ожидание SIGUSR1 без постоянной проверки в цикле.
        if (sigwait(&wake_set, &sig) != 0) _exit(2);
        Message m{};
        // У каждого рабочего свой тип входящего сообщения.
        if (!receive_message(m, index + 1)) _exit(2);
        // Команда Q завершает рабочий процесс.
        if (m.job.op == 'Q') _exit(0);
        // Выполняем полученную арифметическую операцию.
        calculate(m.job);
        m.job.worker = static_cast<long long>(getpid());
        // Тип 100 используется для ответов главному процессу.
        m.type = 100;
        if (!send_message(m)) _exit(2);
    }
}
// Главный процесс отправляет пакет заданий и собирает ответы.
static bool execute(Job *jobs, int count) {
    if (count < 1 || count > WORKERS) return false;
    for (int i = 0; i < count; ++i) {
        Message m{};
        m.type = i + 1; m.job = jobs[i]; m.job.slot = i;
        // Сначала кладём задание в очередь, затем будим нужный процесс сигналом.
        if (!send_message(m) || kill(children[i], SIGUSR1) < 0) {
            std::perror("dispatch"); return false;
        }
    }
    // Собираем ответы. Порядок их прихода может отличаться от порядка отправки.
    for (int i = 0; i < count; ++i) {
        Message m{};
        if (!receive_message(m, 100)) return false;
        if (m.job.slot < 0 || m.job.slot >= count) return false;
        // Возвращаем результат на исходное место по номеру slot.
        jobs[m.job.slot] = m.job;
    }
    for (int i = 0; i < count; ++i) {
        Job &j = jobs[i];
        if (!j.ok) { std::fputs("Arithmetic error or overflow\n", stderr); return false; }
        std::printf("[pid %lld] %c (%.8g, %.8g) = %.12g\n", j.worker, j.op, j.x, j.y, j.value);
    }
    return true;
}
// Создаём очередь и три рабочих процесса.
static bool start_workers() {
    // Блокируем SIGUSR1 до fork, чтобы рабочие могли принимать его через sigwait.
    sigemptyset(&wake_set); sigaddset(&wake_set, SIGUSR1);
    if (sigprocmask(SIG_BLOCK, &wake_set, nullptr) < 0) { std::perror("sigprocmask"); return false; }
    // Создаём отдельную очередь с доступом только для владельца.
    queue_id = msgget(IPC_PRIVATE, IPC_CREAT | 0600);
    if (queue_id < 0) { std::perror("msgget"); return false; }
    for (int i = 0; i < WORKERS; ++i) {
        // fork создаёт дочерний процесс. В нём возвращается 0.
        pid_t p = fork();
        if (p < 0) { std::perror("fork"); return false; }
        if (p == 0) { worker_loop(i); _exit(2); }
        children[i] = p;
    }
    return true;
}
// Отправляем каждому рабочему команду завершения и ждём через waitpid.
static void stop_workers() {
    for (int i = 0; i < WORKERS; ++i) {
        Message m{}; m.type = i + 1; m.job.op = 'Q';
        if (!send_message(m) || kill(children[i], SIGUSR1) < 0) return;
    }
    for (pid_t &p : children) {
        while (waitpid(p, nullptr, 0) < 0 && errno == EINTR) {}
        p = 0;
    }
}
// Точка входа читает коэффициенты, запускает рабочих и решает уравнение.
int main() {
    double a, b, c;
    if (!read_coefficients(a, b, c)) return 1;
    owner = getpid();
    // Регистрируем очистку ресурсов при обычном выходе из программы.
    std::atexit(cleanup);
    if (!start_workers()) return 1;
    bool ok = solve(a, b, c, execute);
    stop_workers();
    return ok ? 0 : 1;
}
