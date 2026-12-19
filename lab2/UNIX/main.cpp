#include "ipc.hpp"
#include <cstdlib>
#include <csignal>
#include <fcntl.h>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

static int queue_id = -1;
static pid_t children[WORKERS]{};
static pid_t owner;
static const char *const programs[WORKERS] = {
    "add", "subtract", "divide", "multiply", "sqrt_worker"
};

// При обычном завершении и обработанных ошибках удаляем очередь и оставшихся детей.
static void cleanup() {
    if (getpid() != owner) return;
    for (pid_t p : children) if (p > 0) kill(p, SIGTERM);
    for (pid_t &p : children) if (p > 0) {
        while (waitpid(p, nullptr, 0) < 0 && errno == EINTR) {}
        p = 0;
    }
    if (queue_id >= 0) { msgctl(queue_id, IPC_RMID, nullptr); queue_id = -1; }
}

// Создаём отдельный процесс и загружаем в него исполняемый файл операции.
static bool launch_worker(int index, const std::string &path) {
    int channel[2];
    if (pipe(channel) < 0) { std::perror("pipe"); return false; }
    // При успешном exec канал закроется автоматически.
    if (fcntl(channel[1], F_SETFD, FD_CLOEXEC) < 0) {
        std::perror("fcntl"); close(channel[0]); close(channel[1]); return false;
    }
    std::string id = std::to_string(queue_id);
    pid_t p = fork();
    if (p < 0) {
        std::perror("fork"); close(channel[0]); close(channel[1]); return false;
    }
    if (p == 0) {
        close(channel[0]);
        execl(path.c_str(), programs[index], id.c_str(), static_cast<char *>(nullptr));
        int error = errno;
        ssize_t written;
        do { written = write(channel[1], &error, sizeof(error)); } while (written < 0 && errno == EINTR);
        _exit(127);
    }
    children[index] = p;
    close(channel[1]);
    int error = 0;
    ssize_t n;
    do { n = read(channel[0], &error, sizeof(error)); } while (n < 0 && errno == EINTR);
    close(channel[0]);
    if (n < 0) { std::perror("read"); return false; }
    if (n != 0) {
        errno = error;
        std::perror(path.c_str());
        return false;
    }
    return true;
}

static bool start_workers(const char *argv0) {
    // Маска наследуется через fork и exec, поэтому ранний сигнал останется ожидающим.
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGUSR1);
    if (sigprocmask(SIG_BLOCK, &signals, nullptr) < 0) {
        std::perror("sigprocmask"); return false;
    }
    queue_id = msgget(IPC_PRIVATE, IPC_CREAT | 0600);
    if (queue_id < 0) { std::perror("msgget"); return false; }
    // Запускаем ./lab2 из каталога сборки, где лежат все пять программ.
    std::string executable = argv0;
    std::size_t slash = executable.find_last_of('/');
    std::string dir = slash == std::string::npos ? "./" : executable.substr(0, slash + 1);
    for (int i = 0; i < WORKERS; ++i) {
        std::string path = dir + programs[i];
        if (!launch_worker(i, path)) return false;
    }
    return true;
}

// В одной группе каждому исполнителю отправляется не больше одного задания.
static bool execute(Job *jobs, int count) {
    if (count < 1 || count > WORKERS) return false;
    bool sent[WORKERS]{};
    for (int i = 0; i < count; ++i)
        if (operation_index(jobs[i].op) < 0) return false;
    int completed = 0;
    while (completed < count) {
        bool used[WORKERS]{};
        int batch = 0;
        for (int i = 0; i < count; ++i) {
            if (sent[i]) continue;
            int index = operation_index(jobs[i].op);
            if (used[index]) continue;
            Message m{};
            m.type = index + 1;
            m.job = jobs[i];
            m.job.slot = i;
            if (!send_message(queue_id, m)) return false;
            if (kill(children[index], SIGUSR1) < 0) { std::perror("kill"); return false; }
            used[index] = true;
            sent[i] = true;
            ++batch;
        }
        for (int i = 0; i < batch; ++i) {
            Message m{};
            if (!receive_message(queue_id, m, 100)) return false;
            if (m.job.slot < 0 || m.job.slot >= count) return false;
            jobs[m.job.slot] = m.job;
        }
        completed += batch;
    }
    for (int i = 0; i < count; ++i) {
        Job &j = jobs[i];
        if (!j.ok) { std::fputs("Arithmetic error or overflow\n", stderr); return false; }
        std::printf("[pid %lld] %c (%.8g, %.8g) = %.12g\n", j.worker, j.op, j.x, j.y, j.value);
    }
    return true;
}

static bool stop_workers() {
    for (int i = 0; i < WORKERS; ++i) {
        Message m{}; m.type = i + 1; m.job.op = 'Q';
        if (!send_message(queue_id, m) || kill(children[i], SIGUSR1) < 0) return false;
    }
    bool ok = true;
    for (pid_t &p : children) {
        int status = 0;
        pid_t r;
        do { r = waitpid(p, &status, 0); } while (r < 0 && errno == EINTR);
        if (r < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) ok = false;
        p = 0;
    }
    return ok;
}

int main(int argc, char **argv) {
    (void)argc;
    double a, b, c;
    if (!read_coefficients(a, b, c)) return 1;
    owner = getpid();
    std::atexit(cleanup);
    if (!start_workers(argv[0])) return 1;
    if (!solve(a, b, c, execute)) return 1;
    return stop_workers() ? 0 : 1;
}
