#pragma once
#include <windows.h>
#include <string>
#include <cstddef>

#ifdef _WINDLL //DLL_PROJECT4_EXPORTS
#define MEMORYLIB_API __declspec(dllexport) // При компиляции DLL
#else
#define MEMORYLIB_API __declspec(dllimport) // При компиляции exe _WINDLL не определён - функция импортируется
#endif

extern "C" { // без искажения имен
    MEMORYLIB_API HANDLE OpenTargetProcess(const wchar_t* processName);
    MEMORYLIB_API void CloseTargetProcess(HANDLE hProcess);

    MEMORYLIB_API int ScanMemoryForValue(HANDLE hProcess, DWORD value, LPVOID* outAddresses, int maxAddresses);

    MEMORYLIB_API int FilterIncreasedValues(HANDLE hProcess, LPVOID* addresses, int count);

    MEMORYLIB_API int FilterExactValue(HANDLE hProcess, LPVOID* addresses, int count, DWORD value);

    MEMORYLIB_API BOOL ReadMemoryValue(HANDLE hProcess, LPVOID address, DWORD* outValue);

    MEMORYLIB_API BOOL WriteMemorySingleValue(HANDLE hProcess, LPVOID address, DWORD newValue);

    MEMORYLIB_API BOOL WriteMemoryValue(HANDLE hProcess, LPVOID* addresses, int count, DWORD newValue);
}
