#include <windows.h>
#include <iostream>
#include <iomanip>
#include <string>
#include <io.h>
#include <fcntl.h>

// Используем wide strings для корректной работы с кириллицей
using std::wcout;
using std::wstring;

// Вспомогательная функция для форматирования размера в байтах
wstring FormatBytes(SIZE_T bytes) {
    const wchar_t* units[] = { L"Б", L"КБ", L"МБ", L"ГБ", L"ТБ" };
    int unitIndex = 0;
    double size = static_cast<double>(bytes);

    while (size >= 1024.0 && unitIndex < 4) {
        size /= 1024.0;
        unitIndex++;
    }

    wchar_t buffer[64];
    swprintf_s(buffer, L"%.2f %s", size, units[unitIndex]);
    return wstring(buffer);
}

// Функция для получения имени архитектуры процессора
wstring GetProcessorArchitectureName(WORD arch) {
    switch (arch) {
    case PROCESSOR_ARCHITECTURE_AMD64:
        return L"x64 (AMD или Intel)";
    case PROCESSOR_ARCHITECTURE_ARM:
        return L"ARM";
    case PROCESSOR_ARCHITECTURE_ARM64:
        return L"ARM64";
    case PROCESSOR_ARCHITECTURE_IA64:
        return L"Intel Itanium";
    case PROCESSOR_ARCHITECTURE_INTEL:
        return L"x86";
    case PROCESSOR_ARCHITECTURE_UNKNOWN:
        return L"Неизвестная";
    default:
        return L"Другая (" + std::to_wstring(arch) + L")";
    }
}

// Функция для получения типа процессора
wstring GetProcessorTypeName(DWORD type) {
    switch (type) {
    case PROCESSOR_INTEL_386:
        return L"Intel 386";
    case PROCESSOR_INTEL_486:
        return L"Intel 486";
    case PROCESSOR_INTEL_PENTIUM:
        return L"Intel Pentium";
    case PROCESSOR_INTEL_IA64:
        return L"Intel IA64";
    case PROCESSOR_AMD_X8664:
        return L"AMD x64";
    default:
        return L"Неизвестный (" + std::to_wstring(type) + L")";
    }
}

void DisplayMemoryInfo() {
    SYSTEM_INFO si;
    ZeroMemory(&si, sizeof(si));

    // Получаем информацию о системе
    GetSystemInfo(&si);

    wcout << L"╔════════════════════════════════════════════════════════════════╗\n";
    wcout << L"║         ИНФОРМАЦИЯ О ПАМЯТИ И АРХИТЕКТУРЕ СИСТЕМЫ             ║\n";
    wcout << L"╚════════════════════════════════════════════════════════════════╝\n\n";

    // ═══════════════════════════════════════════════════════════════════
    // АРХИТЕКТУРА ПРОЦЕССОРА
    // ═══════════════════════════════════════════════════════════════════
    wcout << L"┌─ АРХИТЕКТУРА ПРОЦЕССОРА ─────────────────────────────────────┐\n";
    wcout << L"│ Архитектура:          " << GetProcessorArchitectureName(si.wProcessorArchitecture) << L"\n";
    wcout << L"│ Тип процессора:       " << GetProcessorTypeName(si.dwProcessorType) << L"\n";
    wcout << L"│ Уровень процессора:   " << si.wProcessorLevel << L"\n";
    wcout << L"│ Ревизия процессора:   0x" << std::hex << std::setw(4) << std::setfill(L'0')
        << si.wProcessorRevision << std::dec << L"\n";
    wcout << L"│ Количество процессоров: " << si.dwNumberOfProcessors << L" логических ядер\n";
    wcout << L"└──────────────────────────────────────────────────────────────┘\n\n";

    // ═══════════════════════════════════════════════════════════════════
    // СТРАНИЦЫ ПАМЯТИ
    // ═══════════════════════════════════════════════════════════════════
    wcout << L"┌─ СТРАНИЦЫ ПАМЯТИ ────────────────────────────────────────────┐\n";
    wcout << L"│ Размер страницы:      " << si.dwPageSize << L" байт ("
        << si.dwPageSize / 1024 << L" КБ)\n";
    wcout << L"│ \n";
    wcout << L"│ 💡 Что это значит:\n";
    wcout << L"│    - Минимальная единица выделения памяти\n";
    wcout << L"│    - VirtualAlloc работает с кратными размерами\n";
    wcout << L"│    - Атрибуты защиты применяются к целым страницам\n";
    wcout << L"└──────────────────────────────────────────────────────────────┘\n\n";

    // ═══════════════════════════════════════════════════════════════════
    // АДРЕСНОЕ ПРОСТРАНСТВО ПРИЛОЖЕНИЯ
    // ═══════════════════════════════════════════════════════════════════
    wcout << L"┌─ АДРЕСНОЕ ПРОСТРАНСТВО ПРИЛОЖЕНИЯ ───────────────────────────┐\n";
    wcout << L"│ Минимальный адрес:    0x" << std::hex << std::setw(16) << std::setfill(L'0')
        << reinterpret_cast<uintptr_t>(si.lpMinimumApplicationAddress) << std::dec << L"\n";
    wcout << L"│ Максимальный адрес:   0x" << std::hex << std::setw(16) << std::setfill(L'0')
        << reinterpret_cast<uintptr_t>(si.lpMaximumApplicationAddress) << std::dec << L"\n";

    // Вычисляем диапазон
    SIZE_T addressRange = reinterpret_cast<SIZE_T>(si.lpMaximumApplicationAddress) -
        reinterpret_cast<SIZE_T>(si.lpMinimumApplicationAddress);

    wcout << L"│ Диапазон адресов:     " << FormatBytes(addressRange) << L"\n";
    wcout << L"│ \n";
    wcout << L"│ 💡 Что это значит:\n";
    wcout << L"│    - Ваше приложение может использовать только эти адреса\n";
    wcout << L"│    - На 32-бит: обычно ~2 ГБ пользовательского пространства\n";
    wcout << L"│    - На 64-бит: огромное адресное пространство (ТБ)\n";
    wcout << L"└──────────────────────────────────────────────────────────────┘\n\n";

    // ═══════════════════════════════════════════════════════════════════
    // ГРАНУЛЯРНОСТЬ ВЫДЕЛЕНИЯ
    // ═══════════════════════════════════════════════════════════════════
    wcout << L"┌─ ГРАНУЛЯРНОСТЬ ВЫДЕЛЕНИЯ ────────────────────────────────────┐\n";
    wcout << L"│ Размер гранулы:       " << si.dwAllocationGranularity << L" байт ("
        << si.dwAllocationGranularity / 1024 << L" КБ)\n";
    wcout << L"│ \n";
    wcout << L"│ 💡 Что это значит:\n";
    wcout << L"│    - VirtualAlloc выравнивает адреса по этой границе\n";
    wcout << L"│    - Обычно 64 КБ на Windows (65536 байт)\n";
    wcout << L"│    - Важно для оптимизации больших выделений памяти\n";
    wcout << L"│ \n";
    wcout << L"│ 📌 Пример:\n";
    wcout << L"│    VirtualAlloc(0x12345678, ...) → выровняет до 0x12340000\n";
    wcout << L"└──────────────────────────────────────────────────────────────┘\n\n";

    // ═══════════════════════════════════════════════════════════════════
    // МАСКА АКТИВНЫХ ПРОЦЕССОРОВ
    // ═══════════════════════════════════════════════════════════════════
    wcout << L"┌─ МАСКА АКТИВНЫХ ПРОЦЕССОРОВ ─────────────────────────────────┐\n";
    wcout << L"│ Маска (hex):          0x" << std::hex << si.dwActiveProcessorMask << std::dec << L"\n";
    wcout << L"│ Маска (bin):          ";

    // Выводим в двоичном виде
    for (int i = sizeof(DWORD_PTR) * 8 - 1; i >= 0; --i) {
        wcout << ((si.dwActiveProcessorMask >> i) & 1);
        if (i % 4 == 0 && i > 0) wcout << L" ";
    }
    wcout << L"\n";

    wcout << L"│ \n";
    wcout << L"│ 💡 Что это значит:\n";
    wcout << L"│    - Каждый бит = 1 процессор (ядро)\n";
    wcout << L"│    - Используется для привязки потоков (SetThreadAffinityMask)\n";
    wcout << L"│    - Позволяет оптимизировать работу многопоточных приложений\n";
    wcout << L"└──────────────────────────────────────────────────────────────┘\n\n";

    // ═══════════════════════════════════════════════════════════════════
    // ДОПОЛНИТЕЛЬНАЯ ИНФОРМАЦИЯ О ПАМЯТИ
    // ═══════════════════════════════════════════════════════════════════
    MEMORYSTATUSEX memStatus;
    memStatus.dwLength = sizeof(memStatus);
    if (GlobalMemoryStatusEx(&memStatus)) {
        wcout << L"┌─ СТАТУС ФИЗИЧЕСКОЙ ПАМЯТИ ───────────────────────────────────┐\n";
        wcout << L"│ Загрузка памяти:      " << memStatus.dwMemoryLoad << L"%\n";
        wcout << L"│ Всего физической:     " << FormatBytes(memStatus.ullTotalPhys) << L"\n";
        wcout << L"│ Свободно физической:  " << FormatBytes(memStatus.ullAvailPhys) << L"\n";
        wcout << L"│ Всего виртуальной:    " << FormatBytes(memStatus.ullTotalVirtual) << L"\n";
        wcout << L"│ Свободно виртуальной: " << FormatBytes(memStatus.ullAvailVirtual) << L"\n";
        wcout << L"│ Всего файла подкачки: " << FormatBytes(memStatus.ullTotalPageFile) << L"\n";
        wcout << L"│ Свободно в подкачке:  " << FormatBytes(memStatus.ullAvailPageFile) << L"\n";
        wcout << L"└──────────────────────────────────────────────────────────────┘\n\n";
    }

    // ═══════════════════════════════════════════════════════════════════
    // ПРАКТИЧЕСКИЕ СОВЕТЫ
    // ═══════════════════════════════════════════════════════════════════
    wcout << L"╔════════════════════════════════════════════════════════════════╗\n";
    wcout << L"║                    ПРАКТИЧЕСКИЕ СОВЕТЫ                         ║\n";
    wcout << L"╚════════════════════════════════════════════════════════════════╝\n\n";

    wcout << L"🔹 Размер страницы (" << si.dwPageSize << L" байт):\n";
    wcout << L"   - Используйте для выравнивания буферов ввода-вывода\n";
    wcout << L"   - VirtualProtect работает с кратными размерами\n\n";

    wcout << L"🔹 Гранулярность (" << si.dwAllocationGranularity << L" байт):\n";
    wcout << L"   - VirtualAlloc выравнивает адреса автоматически\n";
    wcout << L"   - Важно при работе с memory-mapped files\n\n";

    wcout << L"🔹 Адресное пространство:\n";
    wcout << L"   - VirtualQueryEx сканирует от min до max адреса\n";
    wcout << L"   - Используйте для поиска утечек памяти\n\n";

    wcout << L"🔹 Количество процессоров (" << si.dwNumberOfProcessors << L"):\n";
    wcout << L"   - Создавайте пулы потоков с учётом этого числа\n";
    wcout << L"   - Оптимально: кол-во потоков ≈ кол-во процессоров\n\n";
}

int main() {
    // КРИТИЧЕСКИ ВАЖНО: настройка консоли для UTF-16
    _setmode(_fileno(stdout), _O_U16TEXT);
    _setmode(_fileno(stdin), _O_U16TEXT);

    DisplayMemoryInfo();

    wcout << L"Нажмите Enter для выхода...";
    std::wcin.get();

    return 0;
}