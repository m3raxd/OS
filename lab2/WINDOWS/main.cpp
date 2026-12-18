#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "solver.hpp"
#include <cstdlib>

// Эта структура хранится в отображённом файле и доступна всем потокам.
struct Shared { Job slots[WORKERS]; };
// Дескрипторы файла, отображения и мьютекса.
static HANDLE file_handle = INVALID_HANDLE_VALUE, mapping = nullptr, mutex_handle = nullptr;
// Для каждого потока есть события начала и окончания работы.
static HANDLE start_event[WORKERS]{}, done_event[WORKERS]{}, threads[WORKERS]{};
// Индекс задаёт отдельную ячейку каждому рабочему потоку.
static DWORD thread_index[WORKERS]{};
// Указатель на область памяти, отображённую из файла.
static Shared *shared = nullptr;
// Имя временного файла, который удаляется при очистке.
static wchar_t temp_name[MAX_PATH]{};

// Выводим код ошибки последнего вызова WinAPI.
static void win_error(const char *where) {
    std::fprintf(stderr, "%s failed (Win32 error %lu)\n", where, GetLastError());
}
// Захватываем мьютекс перед доступом к общей памяти.
static bool lock_shared() {
    DWORD r = WaitForSingleObject(mutex_handle, INFINITE);
    if (r != WAIT_OBJECT_0) {
        if (r == WAIT_ABANDONED) ReleaseMutex(mutex_handle);
        win_error("WaitForSingleObject(mutex)");
        return false;
    }
    return true;
}
// Функция рабочего потока. После каждого задания поток снова ждёт.
static DWORD WINAPI worker(LPVOID arg) {
    DWORD i = *static_cast<DWORD *>(arg);
    for (;;) {
        // Поток спит до сигнала события start_event.
        if (WaitForSingleObject(start_event[i], INFINITE) != WAIT_OBJECT_0) return 2;
        if (!lock_shared()) return 2;
        // Копируем задание под защитой мьютекса.
        Job j = shared->slots[i];
        ReleaseMutex(mutex_handle);
        // Команда Q завершает поток.
        if (j.op == 'Q') return 0;
        // Вычисляем операцию вне мьютекса.
        calculate(j);
        j.worker = static_cast<long long>(GetCurrentThreadId());
        if (!lock_shared()) return 2;
        // Записываем результат в общую память под защитой мьютекса.
        shared->slots[i] = j;
        ReleaseMutex(mutex_handle);
        // Сообщаем главному потоку о готовности результата.
        if (!SetEvent(done_event[i])) return 2;
    }
}
// Останавливаем потоки и закрываем дескрипторы, затем удаляем временный файл.
static void cleanup() {
    // При обычном завершении рабочие ждут задания. При ошибке запуска закрываем созданные ресурсы.
    if (shared && mutex_handle) {
        if (lock_shared()) {
            for (int i = 0; i < WORKERS; ++i) shared->slots[i].op = 'Q';
            ReleaseMutex(mutex_handle);
        }
        for (int i = 0; i < WORKERS; ++i)
            if (threads[i] && start_event[i]) SetEvent(start_event[i]);
    }
    for (HANDLE &t : threads) if (t) {
        WaitForSingleObject(t, INFINITE); CloseHandle(t); t = nullptr;
    }
    for (int i = 0; i < WORKERS; ++i) {
        if (start_event[i]) CloseHandle(start_event[i]);
        if (done_event[i]) CloseHandle(done_event[i]);
    }
    if (shared) UnmapViewOfFile(shared);
    if (mapping) CloseHandle(mapping);
    if (file_handle != INVALID_HANDLE_VALUE) CloseHandle(file_handle);
    if (temp_name[0]) DeleteFileW(temp_name);
    if (mutex_handle) CloseHandle(mutex_handle);
}
// Создаём временный файл, отображение, мьютекс, события и рабочие потоки.
static bool start_workers() {
    wchar_t temp_dir[MAX_PATH]{};
    DWORD n = GetTempPathW(MAX_PATH, temp_dir);
    if (!n || n >= MAX_PATH) { win_error("GetTempPathW"); return false; }
    if (!GetTempFileNameW(temp_dir, L"lab", 0, temp_name)) {
        win_error("GetTempFileNameW"); return false;
    }
    file_handle = CreateFileW(temp_name, GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (file_handle == INVALID_HANDLE_VALUE) { win_error("CreateFileW"); return false; }
    // Создаём объект отображения файла нужного размера.
    mapping = CreateFileMappingW(file_handle, nullptr, PAGE_READWRITE, 0,
                                  sizeof(Shared), nullptr);
    if (!mapping) { win_error("CreateFileMappingW"); return false; }
    // Получаем адрес общей области памяти.
    shared = static_cast<Shared *>(MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)));
    if (!shared) { win_error("MapViewOfFile"); return false; }
    // Создаём мьютекс для защиты общей структуры.
    mutex_handle = CreateMutexW(nullptr, FALSE, nullptr);
    if (!mutex_handle) { win_error("CreateMutexW"); return false; }
    for (int i = 0; i < WORKERS; ++i) {
        // Автоматически сбрасываемое событие будит конкретный поток.
        start_event[i] = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        done_event[i] = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!start_event[i] || !done_event[i]) { win_error("CreateEventW"); return false; }
        thread_index[i] = static_cast<DWORD>(i);
        // Каждый рабочий поток создаётся здесь один раз.
        threads[i] = CreateThread(nullptr, 0, worker, &thread_index[i], 0, nullptr);
        if (!threads[i]) { win_error("CreateThread"); return false; }
    }
    return true;
}
// Передаём задания рабочим потокам и ждём их результатов.
static bool execute(Job *jobs, int count) {
    if (count < 1 || count > WORKERS || !lock_shared()) return false;
    // Записываем задания под защитой мьютекса перед пробуждением потоков.
    for (int i = 0; i < count; ++i) shared->slots[i] = jobs[i];
    ReleaseMutex(mutex_handle);
    for (int i = 0; i < count; ++i) {
        if (!SetEvent(start_event[i])) { win_error("SetEvent"); return false; }
    }
    // Ждём, пока все выбранные потоки сообщат о готовности.
    DWORD r = WaitForMultipleObjects(count, done_event, TRUE, INFINITE);
    if (r != WAIT_OBJECT_0) { win_error("WaitForMultipleObjects"); return false; }
    if (!lock_shared()) return false;
    for (int i = 0; i < count; ++i) jobs[i] = shared->slots[i];
    ReleaseMutex(mutex_handle);
    for (int i = 0; i < count; ++i) {
        Job &j = jobs[i];
        if (!j.ok) { std::fputs("Arithmetic error or overflow\n", stderr); return false; }
        std::printf("[tid %lld] %c (%.8g, %.8g) = %.12g\n", j.worker, j.op, j.x, j.y, j.value);
    }
    return true;
}
// Точка входа читает коэффициенты, запускает рабочих и решает уравнение.
int main() {
    double a, b, c;
    if (!read_coefficients(a, b, c)) return 1;
    // Регистрируем очистку ресурсов при обычном выходе из программы.
    std::atexit(cleanup);
    if (!start_workers()) return 1;
    return solve(a, b, c, execute) ? 0 : 1;
}
