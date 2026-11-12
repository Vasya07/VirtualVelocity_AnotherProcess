#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <iostream>
#include <cstring>
#include <cstddef>
#include <cstdlib>

#pragma pack(push, 1)
struct SharedArea {
    DWORD     msgLen;
    char      msg[256];
    ULONGLONG childBufAddr;
    DWORD     respLen;
};
#pragma pack(pop)

int main(int argc, char** argv)
{
    if (argc < 5) {
        std::cout << "Usage: child.exe <sharedAddr> <parentPID> <evtReq> <evtResp>" << std::endl;
        return 1;
    }

    ULONGLONG sharedAddr = _strtoui64(argv[1], NULL, 10);
    DWORD parentPid = static_cast<DWORD>(std::strtoul(argv[2], NULL, 10));
    HANDLE evtReq = OpenEventA(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, argv[3]);
    HANDLE evtResp = OpenEventA(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, argv[4]);
    if (!evtReq || !evtResp) {
        std::cout << "Open event failed" << std::endl;
        return GetLastError();
    }

    HANDLE hParent = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION, FALSE, parentPid);
    if (!hParent) {
        std::cout << "Open process failed" << std::endl;
        return GetLastError();
    }
    WaitForSingleObject(evtReq, INFINITE);
    SharedArea local;
    SIZE_T bytes = 0;

    if (!ReadProcessMemory(hParent,
        reinterpret_cast<LPCVOID>(sharedAddr),
        &local, sizeof(local), &bytes)) {
        std::cout << "Read process memory failed" << std::endl;
        return GetLastError();
    }
    std::cout << "Child received: " << local.msg << std::endl << "Automatic love success";

    const char* reply = "Hi from child! Will we have an automatic love with you?";
    DWORD replyLen = static_cast<DWORD>(std::strlen(reply)) + 1;
    char* myBuf = static_cast<char*>(VirtualAlloc(NULL, replyLen, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!myBuf) {
        std::cout << "Virtual allocation failed (Automatic love failed)" << std::endl;
        return GetLastError();
    }
    std::memcpy(myBuf, reply, replyLen);

    ULONGLONG myAddr = reinterpret_cast<ULONG_PTR>(myBuf);
    DWORD respLen = replyLen;
    SIZE_T written = 0;
    LPVOID pAddrField = reinterpret_cast<LPVOID>(sharedAddr + offsetof(SharedArea, childBufAddr));
    LPVOID pLenField = reinterpret_cast<LPVOID>(sharedAddr + offsetof(SharedArea, respLen));

    if (!WriteProcessMemory(hParent, pAddrField, &myAddr, sizeof(myAddr), &written) ||
        !WriteProcessMemory(hParent, pLenField, &respLen, sizeof(respLen), &written)) {
        std::cout << "Write process memory failed" << std::endl;
        return GetLastError();
    }

    SetEvent(evtResp);
    Sleep(200);
    VirtualFree(myBuf, 0, MEM_RELEASE);
    CloseHandle(hParent);
    CloseHandle(evtReq);
    CloseHandle(evtResp);
    return 0;
}