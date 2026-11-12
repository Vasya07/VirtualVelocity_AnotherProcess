#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <iostream>
#include <cstring>

#pragma pack(push, 1)
struct SharedArea {
    DWORD     msgLen;
    char      msg[256];
    ULONGLONG childBufAddr;
    DWORD     respLen;
};
#pragma pack(pop)

int main()
{
    SharedArea* shared = static_cast<SharedArea*>(VirtualAlloc(NULL, sizeof(SharedArea), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!shared) {
        std::cout << "Virtual allocation failed" << std::endl;
        return GetLastError();
    }
    ZeroMemory(shared, sizeof(SharedArea));

    HANDLE evtReq = CreateEventA(NULL, FALSE, FALSE, "Local\\EVT_REQ");
    HANDLE evtResp = CreateEventA(NULL, FALSE, FALSE, "Local\\EVT_RESP");
    if (!evtReq || !evtResp) {
        std::cout << "Create event failed" << std::endl;
        return GetLastError();
    }

    DWORD myPid = GetCurrentProcessId();
    char cmdLine[512];
    _snprintf_s(cmdLine, sizeof(cmdLine), _TRUNCATE, "child.exe %llu %lu Local\\EVT_REQ Local\\EVT_RESP",
        static_cast<unsigned long long>(reinterpret_cast<ULONG_PTR>(shared)),
        static_cast<unsigned long>(myPid));

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));

    if (!CreateProcessA(NULL, cmdLine, NULL, NULL, FALSE,
        0, NULL, NULL, &si, &pi)) {
        std::cout << "Create process failed" << std::endl;
        return GetLastError();
    }
    std::cout << "Child PID = " << pi.dwProcessId << std::endl;

    const char* text = "Hello from parent! Will we have an automatic love with you?";
    shared->msgLen = static_cast<DWORD>(std::strlen(text)) + 1;
    std::memcpy(shared->msg, text, shared->msgLen);
    SetEvent(evtReq);
    WaitForSingleObject(evtResp, INFINITE);

    if (shared->childBufAddr == 0 || shared->respLen == 0) {
        std::cout << "Child did not provide a response buffer (Automatic love failed)" << std::endl;
    }
    else {
        char* respBuf = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, shared->respLen));
        SIZE_T bytesRead = 0;
        if (ReadProcessMemory(pi.hProcess,
            reinterpret_cast<LPCVOID>(shared->childBufAddr),
            respBuf, shared->respLen, &bytesRead)) {
            std::cout << std::endl << "Response from child (" << bytesRead << " bytes): " << respBuf << std::endl;
        }
        else {
            std::cout << "Read process memory failed" << std::endl;
        }
        HeapFree(GetProcessHeap(), 0, respBuf);
    }

    WaitForSingleObject(pi.hProcess, INFINITE);
    if (shared->childBufAddr != 0) VirtualFreeEx(pi.hProcess, reinterpret_cast<LPVOID>(shared->childBufAddr), 0, MEM_RELEASE);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    CloseHandle(evtReq);
    CloseHandle(evtResp);
    VirtualFree(shared, 0, MEM_RELEASE);
    return 0;
}