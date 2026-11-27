// Minimal 32-bit injector used to load ac_cheat.dll into ac_client.exe.
//   inject.exe <process.exe> <path\to\dll>
#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cstring>

namespace {

DWORD findPid(const char* exe) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32 pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32First(snap, &pe)) {
        do {
            if (_stricmp(pe.szExeFile, exe) == 0) {
                pid = pe.th32ProcessID;
                break;
            }
        } while (Process32Next(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

bool moduleLoaded(DWORD pid, const char* name) {
    HANDLE snap =
        CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return false;

    MODULEENTRY32 me{};
    me.dwSize = sizeof(me);
    bool found = false;
    if (Module32First(snap, &me)) {
        do {
            if (_stricmp(me.szModule, name) == 0) {
                found = true;
                break;
            }
        } while (Module32Next(snap, &me));
    }
    CloseHandle(snap);
    return found;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("usage: inject.exe <process.exe> <path\\to\\dll>\n");
        return 1;
    }

    char dllPath[MAX_PATH] = {0};
    if (!GetFullPathNameA(argv[2], MAX_PATH, dllPath, nullptr)) {
        std::printf("[-] bad dll path\n");
        return 1;
    }
    if (GetFileAttributesA(dllPath) == INVALID_FILE_ATTRIBUTES) {
        std::printf("[-] dll not found: %s\n", dllPath);
        return 1;
    }

    const DWORD pid = findPid(argv[1]);
    if (!pid) {
        std::printf("[-] process %s is not running\n", argv[1]);
        return 2;
    }
    std::printf("[*] target %s pid=%lu\n", argv[1], pid);

    HANDLE proc = OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
                                  PROCESS_VM_OPERATION | PROCESS_VM_WRITE |
                                  PROCESS_VM_READ,
                              FALSE, pid);
    if (!proc) {
        std::printf("[-] OpenProcess failed (%lu)\n", GetLastError());
        return 3;
    }

    const SIZE_T size = std::strlen(dllPath) + 1;
    void* remote = VirtualAllocEx(proc, nullptr, size, MEM_COMMIT | MEM_RESERVE,
                                  PAGE_READWRITE);
    if (!remote) {
        std::printf("[-] VirtualAllocEx failed (%lu)\n", GetLastError());
        CloseHandle(proc);
        return 3;
    }

    if (!WriteProcessMemory(proc, remote, dllPath, size, nullptr)) {
        std::printf("[-] WriteProcessMemory failed (%lu)\n", GetLastError());
        VirtualFreeEx(proc, remote, 0, MEM_RELEASE);
        CloseHandle(proc);
        return 3;
    }

    const HMODULE kernel = GetModuleHandleA("kernel32.dll");
    const auto loadLibrary = reinterpret_cast<LPTHREAD_START_ROUTINE>(
        GetProcAddress(kernel, "LoadLibraryA"));

    HANDLE thread = CreateRemoteThread(proc, nullptr, 0, loadLibrary, remote, 0,
                                       nullptr);
    if (!thread) {
        std::printf("[-] CreateRemoteThread failed (%lu)\n", GetLastError());
        VirtualFreeEx(proc, remote, 0, MEM_RELEASE);
        CloseHandle(proc);
        return 3;
    }

    WaitForSingleObject(thread, 10000);
    DWORD exitCode = 0;
    GetExitCodeThread(thread, &exitCode);
    CloseHandle(thread);
    VirtualFreeEx(proc, remote, 0, MEM_RELEASE);

    const bool loaded = moduleLoaded(pid, "ac_cheat.dll");
    std::printf("[%c] LoadLibraryA -> 0x%08lX, module %s in target\n",
                loaded ? '+' : '-', exitCode,
                loaded ? "listed" : "NOT listed");
    CloseHandle(proc);
    return loaded ? 0 : 4;
}
