#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>  
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include "../Dll_Project4/Dll_Project4.h"
#pragma comment(lib, "comctl32.lib") 
#pragma comment(lib, "comdlg32.lib")

#define IDC_BTN_STATIC          101
#define IDC_BTN_DYNAMIC         102
#define IDC_EDIT_PROCESS        103
#define IDC_EDIT_VALUE          104
#define IDC_BTN_SCAN            105
#define IDC_BTN_FILTER          106
#define IDC_LISTVIEW            107
#define IDC_EDIT_NEWVALUE       108
#define IDC_BTN_WRITE           109
#define IDC_STATUS              110
#define IDC_BTN_CLOSE           111

#define MAX_DISPLAY_ADDRESSES   50

HWND g_hMainWnd, g_hListView, g_hStatus, g_hEditProcess, g_hEditValue, g_hEditNewValue = NULL;

HANDLE g_hProcess = NULL;
std::vector<LPVOID> g_addresses;
int g_totalAddressCount = 0;
bool g_isDynamicMode = false;

HINSTANCE g_hDLL = NULL;
wchar_t g_loadedDllPath[MAX_PATH] = { 0 };

typedef HANDLE(__cdecl* PFN_OpenTargetProcess)(const wchar_t*);
typedef void(__cdecl* PFN_CloseTargetProcess)(HANDLE);
typedef int(__cdecl* PFN_ScanMemoryForValue)(HANDLE, DWORD, LPVOID*, int);
typedef int(__cdecl* PFN_FilterIncreasedValues)(HANDLE, LPVOID*, int);
typedef BOOL(__cdecl* PFN_ReadMemoryValue)(HANDLE, LPVOID, DWORD*);
typedef BOOL(__cdecl* PFN_WriteMemorySingleValue)(HANDLE, LPVOID, DWORD);

// для хранения адесов функций
PFN_OpenTargetProcess g_pOpenTargetProcess = NULL;
PFN_CloseTargetProcess g_pCloseTargetProcess = NULL;
PFN_ScanMemoryForValue g_pScanMemoryForValue = NULL;
PFN_FilterIncreasedValues g_pFilterIncreasedValues = NULL;
PFN_ReadMemoryValue g_pReadMemoryValue = NULL;
PFN_WriteMemorySingleValue g_pWriteMemorySingleValue = NULL;

HANDLE OpenProcess_Wrapper(const wchar_t* name) {
    if (g_isDynamicMode && g_pOpenTargetProcess)
        return g_pOpenTargetProcess(name); // динам
    else
        return OpenTargetProcess(name); // стат
}

void CloseProcess_Wrapper(HANDLE h) {
    if (g_isDynamicMode && g_pCloseTargetProcess)
        g_pCloseTargetProcess(h);
    else
        CloseTargetProcess(h);
}

int ScanMemory_Wrapper(HANDLE h, DWORD val, LPVOID* addrs, int max) {
    if (g_isDynamicMode && g_pScanMemoryForValue)
        return g_pScanMemoryForValue(h, val, addrs, max);
    else
        return ScanMemoryForValue(h, val, addrs, max);
}

int FilterIncreased_Wrapper(HANDLE h, LPVOID* addrs, int cnt) {
    if (g_isDynamicMode && g_pFilterIncreasedValues)
        return g_pFilterIncreasedValues(h, addrs, cnt);
    else
        return FilterIncreasedValues(h, addrs, cnt);
}

BOOL ReadMemory_Wrapper(HANDLE h, LPVOID addr, DWORD* val) {
    if (g_isDynamicMode && g_pReadMemoryValue)
        return g_pReadMemoryValue(h, addr, val);
    else
        return ReadMemoryValue(h, addr, val);
}

BOOL WriteMemory_Wrapper(HANDLE h, LPVOID addr, DWORD val) {
    if (g_isDynamicMode && g_pWriteMemorySingleValue)
        return g_pWriteMemorySingleValue(h, addr, val);
    else
        return WriteMemorySingleValue(h, addr, val);
}

void SetStatus(const wchar_t* text) {
    SendMessageW(g_hStatus, SB_SETTEXT, 0, (LPARAM)text);
}

void InitListView(HWND hList) {
    LVCOLUMNW lvc = { 0 };
    lvc.mask = LVCF_TEXT | LVCF_WIDTH;

    lvc.pszText = (LPWSTR)L"Индекс";
    lvc.cx = 180;
    ListView_InsertColumn(hList, 0, &lvc);

    lvc.pszText = (LPWSTR)L"Адрес";
    lvc.cx = 180;
    ListView_InsertColumn(hList, 1, &lvc);

    lvc.pszText = (LPWSTR)L"Значение";
    lvc.cx = 180;
    ListView_InsertColumn(hList, 2, &lvc);

    ListView_SetExtendedListViewStyle(hList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
}

void UpdateListView() {
    ListView_DeleteAllItems(g_hListView);

    size_t displayCount = (g_addresses.size() < MAX_DISPLAY_ADDRESSES)
        ? g_addresses.size()
        : MAX_DISPLAY_ADDRESSES;

    for (size_t i = 0; i < displayCount; ++i) {
        DWORD value = 0;
        if (ReadMemory_Wrapper(g_hProcess, g_addresses[i], &value)) {
            LVITEMW lvi = { 0 };
            lvi.mask = LVIF_TEXT;
            lvi.iItem = (int)i;

            wchar_t idx[32];
            swprintf_s(idx, L"%zu", i);
            lvi.pszText = idx;
            ListView_InsertItem(g_hListView, &lvi);

            wchar_t addr[32];
            swprintf_s(addr, L"0x%p", g_addresses[i]);
            ListView_SetItemText(g_hListView, (int)i, 1, addr);

            wchar_t val[32];
            swprintf_s(val, L"%u", value);
            ListView_SetItemText(g_hListView, (int)i, 2, val);
        }
    }

    wchar_t status[256];
    if (g_totalAddressCount > MAX_DISPLAY_ADDRESSES) {
        swprintf_s(status, L"Найдено адресов: %d",
            g_totalAddressCount, MAX_DISPLAY_ADDRESSES, g_totalAddressCount);
    }
    else {
        swprintf_s(status, L"Найдено адресов: %d", g_totalAddressCount);
    }
    SetStatus(status);
}

//*************************************************************************************
bool SelectDllFile(HWND hwnd, wchar_t* filePath, DWORD filePathSize) {
    OPENFILENAMEW ofn = { 0 };

    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = filePath;
    ofn.nMaxFile = filePathSize;
    ofn.lpstrFilter = L"DLL файлы (*.dll)\0*.dll\0Все файлы (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrTitle = L"Выберите DLL для динамической загрузки";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_EXPLORER;

    wchar_t currentDir[MAX_PATH];
    GetCurrentDirectoryW(MAX_PATH, currentDir);
    ofn.lpstrInitialDir = currentDir;

    return GetOpenFileNameW(&ofn) != 0;
}


bool LoadDynamicDLL() {
    wchar_t dllPath[MAX_PATH] = { 0 };
    if (!SelectDllFile(g_hMainWnd, dllPath, MAX_PATH)) {
        return false;
    }
    if (g_hDLL) {
        FreeLibrary(g_hDLL);
        g_hDLL = NULL;
    }

    g_hDLL = LoadLibraryW(dllPath); 
    if (!g_hDLL) {
        wchar_t errorMsg[512];
        swprintf_s(errorMsg, L"Не удалось загрузить DLL:\n%s\n\nКод ошибки: %d",
            dllPath, GetLastError());
        MessageBoxW(g_hMainWnd, errorMsg, L"Ошибка загрузки", MB_ICONERROR);
        return false;
    }

    wcscpy_s(g_loadedDllPath, dllPath);

    g_pOpenTargetProcess = (PFN_OpenTargetProcess)GetProcAddress(g_hDLL, "OpenTargetProcess");
    g_pCloseTargetProcess = (PFN_CloseTargetProcess)GetProcAddress(g_hDLL, "CloseTargetProcess");
    g_pScanMemoryForValue = (PFN_ScanMemoryForValue)GetProcAddress(g_hDLL, "ScanMemoryForValue");
    g_pFilterIncreasedValues = (PFN_FilterIncreasedValues)GetProcAddress(g_hDLL, "FilterIncreasedValues");
    g_pReadMemoryValue = (PFN_ReadMemoryValue)GetProcAddress(g_hDLL, "ReadMemoryValue");
    g_pWriteMemorySingleValue = (PFN_WriteMemorySingleValue)GetProcAddress(g_hDLL, "WriteMemorySingleValue");

    if (!g_pOpenTargetProcess || !g_pScanMemoryForValue ||
        !g_pReadMemoryValue || !g_pWriteMemorySingleValue) {
        wchar_t errorMsg[512];
        swprintf_s(errorMsg, L"Ошибка: DLL не содержит необходимые функции:\n%s\n\n"
            L"Требуются экспорты:\n"
            L"- OpenTargetProcess\n"
            L"- ScanMemoryForValue\n"
            L"- ReadMemoryValue\n"
            L"- WriteMemorySingleValue",
            dllPath);
        MessageBoxW(g_hMainWnd, errorMsg, L"Ошибка", MB_ICONERROR);

        FreeLibrary(g_hDLL);
        g_hDLL = NULL;
        return false;
    }

    return true;
}


void OnCommand(HWND hwnd, WPARAM wParam) {
    switch (LOWORD(wParam)) {
    case IDC_BTN_STATIC:
        if (g_hDLL) {
            FreeLibrary(g_hDLL);
            g_hDLL = NULL;
        }
        g_isDynamicMode = false;
        g_loadedDllPath[0] = 0;

        SetStatus(L"Режим: Статический импорт (DLL подключена при компиляции)");
        MessageBoxW(hwnd, L"Выбран статический импорт DLL\n\n"
            L"DLL подключена через .lib файл при компиляции.",
            L"Информация", MB_ICONINFORMATION);
        break;

    case IDC_BTN_DYNAMIC:
        if (LoadDynamicDLL()) {
            g_isDynamicMode = true;

            wchar_t statusMsg[512];
            swprintf_s(statusMsg, L"Режим: Динамический импорт - %s", g_loadedDllPath);
            SetStatus(statusMsg);

            wchar_t msg[512];
            swprintf_s(msg, L"DLL успешно загружена динамически:\n\n%s", g_loadedDllPath);
            MessageBoxW(hwnd, msg, L"Успех", MB_ICONINFORMATION);
        }
        break;

    case IDC_BTN_SCAN: {
        if (!g_isDynamicMode && g_hDLL == NULL) {

        }

        wchar_t procName[256];
        GetWindowTextW(g_hEditProcess, procName, 256);

        wchar_t valText[64];
        GetWindowTextW(g_hEditValue, valText, 64);
        DWORD searchValue = _wtoi(valText);

        if (g_hProcess) {
            CloseProcess_Wrapper(g_hProcess);
            g_hProcess = NULL;
        }

        SetStatus(L"Открытие процесса...");
        g_hProcess = OpenProcess_Wrapper(procName);

        if (!g_hProcess) {
            MessageBoxW(hwnd, L"Не удалось открыть процесс.\n\n"
                L"Убедитесь что:\n"
                L"- Процесс запущен\n"
                L"- Имя указано правильно (например: Minesweeper.exe)\n"
                L"- Программа запущена с правами администратора",
                L"Ошибка", MB_ICONERROR);
            SetStatus(L"Ошибка открытия процесса");
            break;
        }

        SetStatus(L"Сканирование памяти...");
        const int MAX_ADDRESSES = 100000;
        LPVOID* tempAddrs = new LPVOID[MAX_ADDRESSES]; 

        int count = ScanMemory_Wrapper(g_hProcess, searchValue, tempAddrs, MAX_ADDRESSES);

        g_totalAddressCount = count;

        g_addresses.clear();
        for (int i = 0; i < count; ++i) {
            g_addresses.push_back(tempAddrs[i]);
        }
        delete[] tempAddrs;

        UpdateListView();

        if (count == 0) {
            MessageBoxW(hwnd, L"Адреса не найдены.\n\n"
                L"Попробуйте:\n"
                L"- Проверить правильность значения\n"
                L"- Запустить игру и начать партию",
                L"Результат", MB_ICONINFORMATION);
        }
        else if (count > MAX_DISPLAY_ADDRESSES) {
            wchar_t msg[256];
            swprintf_s(msg, L"Найдено %d адресов.\nОтображено первых %d.\n\n"
                L"Используйте фильтрацию для уточнения результатов.",
                count, MAX_DISPLAY_ADDRESSES);
            MessageBoxW(hwnd, msg, L"Информация", MB_ICONINFORMATION);
        }
        break;
    }

    case IDC_BTN_FILTER: {
        if (!g_hProcess || g_addresses.empty()) {
            MessageBoxW(hwnd, L"Сначала выполните сканирование", L"Ошибка", MB_ICONWARNING);
            break;
        }

        SetStatus(L"Фильтрация увеличенных значений...");

        LPVOID* tempAddrs = new LPVOID[g_addresses.size()]; //создается на основе текущего размера g_addresses
        for (size_t i = 0; i < g_addresses.size(); ++i) {
            tempAddrs[i] = g_addresses[i];
        }

        int newCount = FilterIncreased_Wrapper(g_hProcess, tempAddrs, (int)g_addresses.size());

        g_totalAddressCount = newCount;

        g_addresses.clear();
        for (int i = 0; i < newCount; ++i) {
            g_addresses.push_back(tempAddrs[i]);
        }
        delete[] tempAddrs;

        UpdateListView();
        break;
    }

    case IDC_BTN_WRITE: {
        int selectedIdx = ListView_GetNextItem(g_hListView, -1, LVNI_SELECTED);
        if (selectedIdx == -1) {
            MessageBoxW(hwnd, L"Выберите адрес из списка", L"Ошибка", MB_ICONWARNING);
            break;
        }

        wchar_t newValText[64];
        GetWindowTextW(g_hEditNewValue, newValText, 64);
        DWORD newValue = _wtoi(newValText);

        if (WriteMemory_Wrapper(g_hProcess, g_addresses[selectedIdx], newValue)) {
            MessageBoxW(hwnd, L"Значение успешно изменено!", L"Успех", MB_ICONINFORMATION);
            UpdateListView();
        }
        else {
            MessageBoxW(hwnd, L"Ошибка записи в память.\n\n"
                L"Возможно, память защищена или процесс закрылся.",
                L"Ошибка", MB_ICONERROR);
        }
        break;
    }

    case IDC_BTN_CLOSE:
        if (g_hProcess) {
            CloseProcess_Wrapper(g_hProcess);
            g_hProcess = NULL;
            g_addresses.clear();
            g_totalAddressCount = 0;
            UpdateListView();
            SetStatus(L"Процесс закрыт");
        }
        break;
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: { 
        CreateWindowW(L"BUTTON", L"Статический импорт",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            10, 10, 200, 30, hwnd, (HMENU)IDC_BTN_STATIC, NULL, NULL);

        CreateWindowW(L"BUTTON", L"Динамический импорт (выбрать DLL)",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            220, 10, 300, 30, hwnd, (HMENU)IDC_BTN_DYNAMIC, NULL, NULL);

        CreateWindowW(L"STATIC", L"Имя процесса:",
            WS_CHILD | WS_VISIBLE,
            10, 55, 115, 20, hwnd, NULL, NULL, NULL);

        g_hEditProcess = CreateWindowW(L"EDIT", L"Minesweeper.exe",
            WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
            130, 50, 170, 25, hwnd, (HMENU)IDC_EDIT_PROCESS, NULL, NULL);

        CreateWindowW(L"STATIC", L"Значение для поиска: ",
            WS_CHILD | WS_VISIBLE,
            310, 55, 150, 20, hwnd, NULL, NULL, NULL);

        g_hEditValue = CreateWindowW(L"EDIT", L"0",
            WS_CHILD | WS_VISIBLE | WS_BORDER | ES_NUMBER,
            465, 50, 55, 25, hwnd, (HMENU)IDC_EDIT_VALUE, NULL, NULL);

        CreateWindowW(L"BUTTON", L"Сканировать память",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            10, 90, 175, 30, hwnd, (HMENU)IDC_BTN_SCAN, NULL, NULL);

        CreateWindowW(L"BUTTON", L"Фильтр (увеличенные)",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            190, 90, 180, 30, hwnd, (HMENU)IDC_BTN_FILTER, NULL, NULL);

        CreateWindowW(L"BUTTON", L"Закрыть процесс",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            375, 90, 145, 30, hwnd, (HMENU)IDC_BTN_CLOSE, NULL, NULL);

        g_hListView = CreateWindowW(WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SINGLESEL,
            10, 135, 510, 300, hwnd, (HMENU)IDC_LISTVIEW, NULL, NULL);
        InitListView(g_hListView);

        CreateWindowW(L"STATIC", L"Новое значение:",
            WS_CHILD | WS_VISIBLE,
            10, 450, 120, 20, hwnd, NULL, NULL, NULL);

        g_hEditNewValue = CreateWindowW(L"EDIT", L"0",
            WS_CHILD | WS_VISIBLE | WS_BORDER | ES_NUMBER,
            135, 445, 90, 25, hwnd, (HMENU)IDC_EDIT_NEWVALUE, NULL, NULL);

        CreateWindowW(L"BUTTON", L"Записать выбранный адрес",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            270, 445, 250, 30, hwnd, (HMENU)IDC_BTN_WRITE, NULL, NULL);

        g_hStatus = CreateWindowW(STATUSCLASSNAMEW, L"Готов к работе",
            WS_CHILD | WS_VISIBLE,
            0, 0, 0, 0, hwnd, (HMENU)IDC_STATUS, NULL, NULL);

        SetStatus(L"Выберите тип импорта DLL.");
        break;
    }

    case WM_COMMAND:
        OnCommand(hwnd, wParam);
        break;

    case WM_SIZE: {
        RECT rcClient;
        GetClientRect(hwnd, &rcClient);
        SendMessageW(g_hStatus, WM_SIZE, 0, 0);
        break;
    }

    case WM_DESTROY:
        if (g_hProcess) {
            CloseProcess_Wrapper(g_hProcess);
        }
        if (g_hDLL) {
            FreeLibrary(g_hDLL);
        }
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    return 0;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
    INITCOMMONCONTROLSEX icex;
    icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icex.dwICC = ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icex);

    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"MemoryScannerClass";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);

    if (!RegisterClassW(&wc)) {
        MessageBoxW(NULL, L"Ошибка регистрации класса окна", L"Ошибка", MB_ICONERROR);
        return 1;
    }

    g_hMainWnd = CreateWindowW(
        L"MemoryScannerClass",
        L"Статический/Динамический импорт DLL",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 550, 540,
        NULL, NULL, hInstance, NULL
    );

    if (!g_hMainWnd) {
        MessageBoxW(NULL, L"Ошибка создания окна", L"Ошибка", MB_ICONERROR);
        return 1;
    }

    ShowWindow(g_hMainWnd, nCmdShow);
    UpdateWindow(g_hMainWnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return (int)msg.wParam;
}