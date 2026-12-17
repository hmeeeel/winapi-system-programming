#include "pch.h"
#define NOMINMAX
#include "DLL_Project4.h"
#include <TlHelp32.h>

struct AddressInfo {
    LPVOID address;
    DWORD previousValue;
};

static std::vector<AddressInfo> g_trackedAddresses;

static bool IsReadableProtect(DWORD protect) {
    if (protect & PAGE_GUARD)     return false;
    if (protect == PAGE_NOACCESS) return false;

    const DWORD readable =
        PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
        PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;

    return (protect & readable) != 0;
}

static DWORD GetPidByNameW(const std::wstring& processName) {
    DWORD pid = 0;

    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);

    //PROCESSENTRY32W {
    //    DWORD   dwSize;              // Размер структуры
    //    DWORD   cntUsage;            // Счётчик использования 
    //    DWORD   th32ProcessID;       // PID процесса
    //    ULONG_PTR th32DefaultHeapID; // Heap ID
    //    DWORD   th32ModuleID;        // Module ID 
    //    DWORD   cntThreads;          // Количество потоков
    //    DWORD   th32ParentProcessID; // PID родительского процесса
    //    LONG    pcPriClassBase;      // Базовый приоритет
    //    DWORD   dwFlags;             // Флаги
    //    WCHAR   szExeFile[MAX_PATH]; // ИМЯ ФАЙЛА 

    if (Process32FirstW(hSnap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, processName.c_str()) == 0) {
                pid = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(hSnap, &pe));
    }

    CloseHandle(hSnap);
    return pid;
}

static bool SafeWrite(HANDLE hProcess, LPVOID addr, const void* data, SIZE_T size) {
    SIZE_T written = 0;

    if (WriteProcessMemory(hProcess, addr, data, size, &written) && written == size)
        return true;

    //  измен защиту страницы
    MEMORY_BASIC_INFORMATION mbi{};
    //MEMORY_BASIC_INFORMATION {
    //    PVOID BaseAddress;      // Базовый адрес региона
    //    SIZE_T RegionSize;      // Размер региона
    //    DWORD State;           // MEM_COMMIT, MEM_RESERVE, MEM_FREE
    //    DWORD Protect;         // Защита страниц
    //    DWORD Type;           // MEM_IMAGE, MEM_MAPPED, MEM_PRIVATE

    if (!VirtualQueryEx(hProcess, addr, &mbi, sizeof(mbi)))
        return false;
    DWORD oldProtect = 0; 
    if (!VirtualProtectEx(hProcess, mbi.BaseAddress, mbi.RegionSize, PAGE_READWRITE, &oldProtect))
        return false;
    bool success = false;
    if (WriteProcessMemory(hProcess, addr, data, size, &written) && written == size) {
        success = true;
    }
    DWORD dummy = 0;
    VirtualProtectEx(hProcess, mbi.BaseAddress, mbi.RegionSize, oldProtect, &dummy);

    return success;
}

// сканирование 4-байтовых
static void ScanProcessForDword(HANDLE hProcess, DWORD value, std::vector<LPVOID>& out) {
    out.clear();

    SYSTEM_INFO si{};
    GetSystemInfo(&si);

    auto minAddr = reinterpret_cast<BYTE*>(si.lpMinimumApplicationAddress);
    auto maxAddr = reinterpret_cast<BYTE*>(si.lpMaximumApplicationAddress);

    BYTE* currentAddr = minAddr;

    while (currentAddr < maxAddr) {
        MEMORY_BASIC_INFORMATION mbi{};

        SIZE_T queried = VirtualQueryEx(hProcess, currentAddr, &mbi, sizeof(mbi));
        if (queried == 0) break;

        bool isCommitted = (mbi.State == MEM_COMMIT); // память выделена
        if (isCommitted && IsReadableProtect(mbi.Protect)) { // можно читать
            SIZE_T regionSize = mbi.RegionSize;
            auto regionBase = static_cast<BYTE*>(mbi.BaseAddress);
\
            std::unique_ptr<BYTE[]> buffer(new (std::nothrow) BYTE[regionSize]);
            if (buffer) {
                SIZE_T bytesRead = 0;

                if (ReadProcessMemory(hProcess, regionBase, buffer.get(), regionSize, &bytesRead)
                    && bytesRead >= sizeof(DWORD)) {
 
                    for (SIZE_T offset = 0; offset + sizeof(DWORD) <= bytesRead; offset += 4) {
                        DWORD foundValue = *reinterpret_cast<DWORD*>(buffer.get() + offset);

                        if (foundValue == value) {
                            out.push_back(regionBase + offset);
                        }
                    }
                }
            }
        }
        currentAddr += mbi.RegionSize;
    }
}


extern "C" {

    MEMORYLIB_API HANDLE OpenTargetProcess(const wchar_t* processName) {
        if (!processName) return nullptr;

        DWORD pid = GetPidByNameW(processName);
        if (!pid) return nullptr;

        HANDLE hProcess = ::OpenProcess(
            PROCESS_QUERY_INFORMATION | //VirtualQueryEx
            PROCESS_VM_READ |            // ReadProcessMemory
            PROCESS_VM_WRITE | PROCESS_VM_OPERATION,       // VirtualProtectEx
            FALSE, pid
        );

        return hProcess;
    }

    MEMORYLIB_API void CloseTargetProcess(HANDLE hProcess) {
        if (!hProcess) return;

        g_trackedAddresses.clear();

        CloseHandle(hProcess);
    }

    MEMORYLIB_API int ScanMemoryForValue(HANDLE hProcess, DWORD value,
        LPVOID* outAddresses, int maxAddresses) {
        if (!hProcess || !outAddresses || maxAddresses <= 0)
            return 0;

        std::vector<LPVOID> foundAddresses;
        ScanProcessForDword(hProcess, value, foundAddresses);

        int count = 0;
        g_trackedAddresses.clear();

        for (auto addr : foundAddresses) {
            if (count >= maxAddresses) break;

            outAddresses[count++] = addr;

            AddressInfo info;
            info.address = addr;
            info.previousValue = value;
            g_trackedAddresses.push_back(info);
        }

        return count;
    }

    MEMORYLIB_API int FilterIncreasedValues(HANDLE hProcess,
        LPVOID* addresses, int count) {
        if (!hProcess || !addresses || count <= 0)
            return 0;

        int newCount = 0;

        for (int i = 0; i < count; ++i) {
            LPVOID addr = addresses[i];
            DWORD currentValue = 0;
            SIZE_T bytesRead = 0;

            if (ReadProcessMemory(hProcess, addr, &currentValue,
                sizeof(currentValue), &bytesRead)
                && bytesRead == sizeof(currentValue)) {

                DWORD previousValue = 0;
                bool found = false;

                for (size_t j = 0; j < g_trackedAddresses.size(); ++j) {
                    if (g_trackedAddresses[j].address == addr) {
                        previousValue = g_trackedAddresses[j].previousValue;
                        found = true;

                        if (currentValue > previousValue) {
                            addresses[newCount++] = addr;
                            g_trackedAddresses[j].previousValue = currentValue;
                        }
                        break;
                    }
                }
            }
        }

        return newCount;
    }

    MEMORYLIB_API int FilterExactValue(HANDLE hProcess,
        LPVOID* addresses, int count, DWORD value) {
        if (!hProcess || !addresses || count <= 0)
            return 0;

        int newCount = 0;

        for (int i = 0; i < count; ++i) {
            LPVOID addr = addresses[i];
            DWORD currentValue = 0;
            SIZE_T bytesRead = 0;

            if (ReadProcessMemory(hProcess, addr, &currentValue,
                sizeof(currentValue), &bytesRead)
                && bytesRead == sizeof(currentValue)) {

                if (currentValue == value) {
                    addresses[newCount++] = addr;
                }
            }
        }

        return newCount;
    }

    MEMORYLIB_API BOOL ReadMemoryValue(HANDLE hProcess, LPVOID address, DWORD* outValue) {
        if (!hProcess || !address || !outValue)
            return FALSE;

        SIZE_T bytesRead = 0;
        if (ReadProcessMemory(hProcess, address, outValue,
            sizeof(DWORD), &bytesRead)
            && bytesRead == sizeof(DWORD)) {
            return TRUE;
        }

        return FALSE;
    }

    MEMORYLIB_API BOOL WriteMemorySingleValue(HANDLE hProcess,
        LPVOID address, DWORD newValue) {
        if (!hProcess || !address)
            return FALSE;

        return SafeWrite(hProcess, address, &newValue, sizeof(newValue)) ? TRUE : FALSE;
    }

    MEMORYLIB_API BOOL WriteMemoryValue(HANDLE hProcess,
        LPVOID* addresses, int count, DWORD newValue) {
        if (!hProcess || !addresses || count <= 0)
            return FALSE;

        BOOL allSuccess = TRUE;

        for (int i = 0; i < count; ++i) {
            if (!SafeWrite(hProcess, addresses[i], &newValue, sizeof(newValue))) {
                allSuccess = FALSE;
            }
        }

        return allSuccess;
    }

}