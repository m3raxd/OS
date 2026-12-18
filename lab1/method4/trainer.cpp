#include <stdio.h>
#include <windows.h>

#define PROGNAME ".\\CRACK103m.exe"

DWORD p = 0x004010B5;   // адрес байт jnz
WORD  nopnop = 0x9090;  // код команд NOP NOP

int main() {
    STARTUPINFO si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));

    // Запускаем в ПРИОСТАНОВЛЕННОМ состоянии -- код ещё не выполнялся
    BOOL created = CreateProcess(PROGNAME, (LPSTR)"", NULL, NULL, FALSE,
        CREATE_SUSPENDED, NULL, NULL, &si, &pi);

    if (!created) {
        printf("CreateProcess failed, error %lu\n", GetLastError());
        system("pause >nul");
        return 1;
    }
    printf("CRACK103m.exe created suspended, PID = %lu\n", pi.dwProcessId);

    BYTE before[2] = {0, 0};
    ReadProcessMemory(pi.hProcess, (void *) p, before, 2, NULL);
    printf("Bytes at 0x%08X before patch: %02X %02X\n", p, before[0], before[1]);

    DWORD oldProtect;
    VirtualProtectEx(pi.hProcess, (void *) p, 2, PAGE_EXECUTE_READWRITE, &oldProtect);
    BOOL written = WriteProcessMemory(pi.hProcess, (void *) p, &nopnop, 2, NULL);

    BYTE after[2] = {0, 0};
    ReadProcessMemory(pi.hProcess, (void *) p, after, 2, NULL);
    printf("Bytes at 0x%08X after patch:  %02X %02X\n", p, after[0], after[1]);

    if (!written) {
        printf("WriteProcessMemory FAILED, error %lu\n", GetLastError());
    }

    printf("\nResuming CRACK103m.exe now -- enter any password below:\n\n");

    // Теперь "будим" процесс -- он начнёт исполняться с уже пропатченным кодом
    ResumeThread(pi.hThread);

    // Ждём, пока CRACK103m.exe полностью отработает и выведет результат
    WaitForSingleObject(pi.hProcess, INFINITE);

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    printf("\n--- CRACK103m.exe finished ---\n");
    system("pause >nul");
    return 0;
}