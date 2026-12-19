#include "worker_runtime.hpp"
#include <cstdlib>

static HANDLE file_handle = INVALID_HANDLE_VALUE, mapping = nullptr, mutex_handle = nullptr;
static HANDLE stop_event = nullptr, threads[WORKERS]{};
static WorkerContext contexts[WORKERS]{};
static Shared *shared = nullptr;
static wchar_t temp_name[MAX_PATH]{};

using ThreadFunction = DWORD (WINAPI *)(LPVOID);
static const ThreadFunction functions[WORKERS] = {
    add_worker, subtract_worker, divide_worker, multiply_worker, sqrt_worker
};

// При выходе будим все потоки, ждём их завершения и закрываем ресурсы.
static void cleanup() {
    if (stop_event) SetEvent(stop_event);
    for (HANDLE &t : threads) if (t) {
        WaitForSingleObject(t, INFINITE);
        CloseHandle(t);
        t = nullptr;
    }
    for (WorkerContext &c : contexts) {
        if (c.start) CloseHandle(c.start);
        if (c.done) CloseHandle(c.done);
    }
    if (stop_event) CloseHandle(stop_event);
    if (shared) UnmapViewOfFile(shared);
    if (mapping) CloseHandle(mapping);
    if (file_handle != INVALID_HANDLE_VALUE) CloseHandle(file_handle);
    if (temp_name[0]) DeleteFileW(temp_name);
    if (mutex_handle) CloseHandle(mutex_handle);
}

static bool start_workers() {
    wchar_t temp_dir[MAX_PATH]{};
    DWORD n = GetTempPathW(MAX_PATH, temp_dir);
    if (!n || n >= MAX_PATH) { win_error("GetTempPathW"); return false; }
    if (!GetTempFileNameW(temp_dir, L"lab", 0, temp_name)) {
        win_error("GetTempFileNameW"); return false;
    }
    file_handle = CreateFileW(temp_name, GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (file_handle == INVALID_HANDLE_VALUE) { win_error("CreateFileW"); return false; }
    // Отображаем временный файл в память для обмена заданиями.
    mapping = CreateFileMappingW(file_handle, nullptr, PAGE_READWRITE, 0, sizeof(Shared), nullptr);
    if (!mapping) { win_error("CreateFileMappingW"); return false; }
    shared = static_cast<Shared *>(MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)));
    if (!shared) { win_error("MapViewOfFile"); return false; }
    mutex_handle = CreateMutexW(nullptr, FALSE, nullptr);
    stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!mutex_handle || !stop_event) { win_error("CreateMutexW/CreateEventW"); return false; }

    for (int i = 0; i < WORKERS; ++i) {
        WorkerContext &c = contexts[i];
        c.index = i; c.shared = shared; c.mutex = mutex_handle; c.stop = stop_event;
        c.start = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        c.done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!c.start || !c.done) { win_error("CreateEventW"); return false; }
    }
    // Каждый поток создаётся один раз и получает постоянный контекст.
    for (int i = 0; i < WORKERS; ++i) {
        threads[i] = CreateThread(nullptr, 0, functions[i], &contexts[i], 0, nullptr);
        if (!threads[i]) { win_error("CreateThread"); return false; }
    }
    return true;
}

// Передаём задания потокам по их операциям и получаем результаты.
static bool execute(Job *jobs, int count) {
    if (count < 1 || count > WORKERS) return false;
    bool sent[WORKERS]{};
    for (int i = 0; i < count; ++i)
        if (operation_index(jobs[i].op) < 0) return false;
    int completed = 0;
    while (completed < count) {
        int positions[WORKERS];
        for (int &position : positions) position = -1;
        int batch = 0;
        if (!lock_shared(mutex_handle)) return false;
        // Один поток получает не более одного задания за один проход.
        for (int i = 0; i < count; ++i) {
            if (sent[i]) continue;
            int index = operation_index(jobs[i].op);
            if (positions[index] >= 0) continue;
            positions[index] = i;
            shared->slots[index] = jobs[i];
            sent[i] = true;
            ++batch;
        }
        ReleaseMutex(mutex_handle);
        for (int i = 0; i < WORKERS; ++i) {
            if (positions[i] >= 0 && !SetEvent(contexts[i].start)) {
                win_error("SetEvent"); return false;
            }
        }
        for (int i = 0; i < WORKERS; ++i) {
            if (positions[i] < 0) continue;
            // При аварийном выходе потока ожидание также завершится.
            HANDLE waits[] = {contexts[i].done, threads[i]};
            if (WaitForMultipleObjects(2, waits, FALSE, INFINITE) != WAIT_OBJECT_0) return false;
        }
        if (!lock_shared(mutex_handle)) return false;
        for (int i = 0; i < WORKERS; ++i)
            if (positions[i] >= 0) jobs[positions[i]] = shared->slots[i];
        ReleaseMutex(mutex_handle);
        completed += batch;
    }
    for (int i = 0; i < count; ++i) {
        Job &j = jobs[i];
        if (!j.ok) { std::fputs("Arithmetic error or overflow\n", stderr); return false; }
        std::printf("[tid %lld] %c (%.8g, %.8g) = %.12g\n", j.worker, j.op, j.x, j.y, j.value);
    }
    return true;
}

int main() {
    double a, b, c;
    if (!read_coefficients(a, b, c)) return 1;
    std::atexit(cleanup);
    if (!start_workers()) return 1;
    return solve(a, b, c, execute) ? 0 : 1;
}
