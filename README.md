# Системное программирование (Windows, C++ / WinAPI)

Сборник лабораторных работ по курсу **«Системное программирование»**. Все проекты написаны на **C++** с использованием **Win32 API** (GDI, GDI+, Advapi32, ComCtl32, ToolHelp32) в среде **Visual Studio 2022**.

## Содержание

| № | Тема | Папка | Ключевые технологии и WinAPI |
|:-:|:-----|:------|:-----------------------------|
| 1 | Обработка сообщений, GDI и аффинные преобразования | [`lab1-gdi-movement`](lab1-gdi-movement/) | `WNDCLASSEX`, `WM_PAINT`, `WM_KEYDOWN`, `WM_MOUSEWHEEL`, `CreateAcceleratorTable`, матрица переноса 3×3 |
| 2 | Шрифты и вывод текста в GDI | [`lab2-fonts-and-text`](lab2-fonts-and-text/) | `CreateFont`, `CreateFontIndirect`, `DrawText`, `ExtTextOutW`, `GM_ADVANCED`, `SetWorldTransform` (`XFORM`) |
| 3 | Работа с реестром Windows и правами доступа (ACL) | [`lab3-registry-manager`](lab3-registry-manager/) | `RegCreateKeyEx`, `RegSetValueEx`, `RegEnumValue`, `RegEnumKeyEx`, `RegDeleteTree`, `RegGetKeySecurity`, `SetEntriesInAcl`, `RegSetKeySecurity` |
| 4 | Динамические библиотеки (DLL) и виртуальная память процессов | [`lab4-dll-memory-scanner`](lab4-dll-memory-scanner/) | `__declspec(dllexport/dllimport)`, `LoadLibraryW`, `GetProcAddress`, `VirtualQueryEx`, `ReadProcessMemory`, `WriteProcessMemory`, `VirtualProtectEx`, `GetSystemInfo` |
| 5 | Многопоточность, синхронизация и профилирование | [`lab5-multithreaded-image`](lab5-multithreaded-image/) | `CreateThread`, `GDI+`, `std::mutex`, `std::condition_variable`, `std::atomic`, `PostMessageW`, `QueryPerformanceCounter` |

---

## Описание лабораторных работ

### Лабораторная работа №1 — Графика GDI, обработка сообщений и аффинный перенос

**Папка:** [`lab1-gdi-movement/`](lab1-gdi-movement/) (`WindowsProject.sln`)

WinAPI-приложение с отрисовкой и интерактивным перемещением прямоугольника внутри клиентской области окна.

**Реализовано:**
- Регистрация класса окна (`RegisterClassEx`), создание окна (`CreateWindow`) и основной цикл обработки сообщений с поддержкой таблицы акселераторов (`CreateAcceleratorTable`, `TranslateAccelerator`).
- Отрисовка фигуры через контекст устройства (`BeginPaint` / `EndPaint`, `CreateSolidBrush`, `SelectObject`, `Rectangle`, `DeleteObject`) и перерисовка через `InvalidateRect`.
- Перемещение вершин прямоугольника с помощью матрицы аффинного переноса 3×3 в однородных координатах (`transl`, `Affine`, `TransRect`).
- Контроль границ клиентской области (`GetClientRect`) перед применением перемещения.
- Диалог подтверждения выхода (`WM_CLOSE` → `MessageBox`).

**Управление:**
- `I`, `J`, `K`, `L` — перемещение прямоугольника вверх, влево, вниз, вправо.
- **Колесо мыши** — движение по диагонали; **колесо мыши + `Ctrl`** — движение по противоположной диагонали.
- `Ctrl + Alt + Z` — горячая клавиша (акселератор) для закрытия приложения.

---

### Лабораторная работа №2 — Шрифты, форматирование и трансформации текста в GDI

**Папка:** [`lab2-fonts-and-text/`](lab2-fonts-and-text/)

Состоит из двух независимых WinAPI-приложений:

1. **Таблица со шрифтами** — [`WinFont1/`](lab2-fonts-and-text/WinFont1/) (`WinFont1.sln`)
   - Интерактивная таблица размером 15×3 с автоматическим пересчётом высоты каждой строки под содержимое (`DrawText` с флагами `DT_CALCRECT | DT_WORDBREAK`).
   - Выбор ячейки кликом мыши (`WM_LBUTTONDOWN`) и редактирование текста с клавиатуры (`WM_CHAR`, `Backspace`).
   - Демонстрация параметров `CreateFont`: высота ячейки (`+12`) vs высота символов (`-12`), семейства шрифтов (`FF_MODERN`, `FF_ROMAN`, `FF_SWISS`, `FF_SCRIPT`), режимы качества и сглаживания (`DEFAULT`, `DRAFT`, `PROOF`, `NONANTIALIASED`, `ANTIALIASED`, `CLEARTYPE`), цвета текста и TrueType-шрифты.

2. **Текст по окружности** — [`WinCircle/`](lab2-fonts-and-text/WinCircle/) (`WinCircle.sln`)
   - Ввод произвольного текста с клавиатуры (`WM_CHAR`, `Backspace`) и динамическая отрисовка символов по вершинам правильного *n*-угольника, вписанного в окружность.
   - Поворот каждого символа перпендикулярно радиусу через расширенный графический режим (`SetGraphicsMode(hdc, GM_ADVANCED)`), мировую матрицу трансформации (`SetWorldTransform` / `XFORM`) и `ExtTextOutW`.
   - Изменение радиуса окружности прокруткой колеса мыши (`WM_MOUSEWHEEL`, диапазон 5–420 px).

---

### Лабораторная работа №3 — Менеджер реестра Windows и управление правами доступа

**Папка:** [`lab3-registry-manager/`](lab3-registry-manager/) (`WindowsProject3.sln`)

GUI-приложение на WinAPI (`ListView`, `ComboBox`, `Edit`, `RadioButton`) для работы с иерархией реестра Windows и дескрипторами безопасности (DACL/ACE).

**Реализовано:**
- Работа с пятью корневыми разделами: `HKEY_CURRENT_USER`, `HKEY_LOCAL_MACHINE`, `HKEY_CLASSES_ROOT`, `HKEY_USERS`, `HKEY_CURRENT_CONFIG`.
- **Создание и изменение** разделов и параметров типов `REG_SZ` (строка) и `REG_DWORD` (32-битное число) через `RegCreateKeyEx` и `RegSetValueEx`.
- **Поиск и просмотр** раздела: перечисление параметров (`RegEnumValue`), дочерних подразделов (`RegEnumKeyEx`), количества записей и времени последнего изменения (`RegQueryInfoKey`, `FileTimeToSystemTime`, `SystemTimeToTzSpecificLocalTime`).
- **Удаление** отдельного параметра (`RegDeleteValue`) или всего раздела вместе с подразделами (`RegDeleteTree`) с окном подтверждения.
- **Просмотр прав доступа (DACL/ACE):** извлечение дескриптора безопасности (`RegGetKeySecurity`), разбор записей `ALLOW`/`DENY` (`GetAclInformation`, `GetAce`), преобразование SID в имя учётной записи (`LookupAccountSid`, `ConvertSidToStringSid`) и расшифровка битовой маски (`KEY_ALL_ACCESS`, `KEY_READ`, `KEY_WRITE`, `DELETE`, `WRITE_DAC` и др.).
- **Изменение прав доступа:** разрешение (`GRANT_ACCESS`) или запрет (`DENY_ACCESS`) выбранного уровня доступа для указанного имени пользователя/группы или SID (`LookupAccountName`, `ConvertStringSidToSid`, `SetEntriesInAcl`, `RegSetKeySecurity`).
- **Оценка размера реестра:** подсчёт и отображение суммарного размера файлов кустов (`SYSTEM`, `SOFTWARE`, `SECURITY`, `SAM`, `DEFAULT`, `COMPONENTS`, `DRIVERS`, `NTUSER.DAT`, `UsrClass.dat` и др.).

---

### Лабораторная работа №4 — Создание DLL (статический и динамический импорт) и сканирование виртуальной памяти

**Папка:** [`lab4-dll-memory-scanner/`](lab4-dll-memory-scanner/)

Включает основное клиент-библиотечное решение и вспомогательную консольную утилиту:

1. **Сканер и редактор памяти процессов** — [`MemoryScanner/`](lab4-dll-memory-scanner/MemoryScanner/) (`WindowsProject4.sln`)
   - **Библиотека `Dll_Project4` (`Dll_Project4.dll`):**
     - Экспортирует C-интерфейс (`extern "C"`, `__declspec(dllexport)` / `__declspec(dllimport)`): `OpenTargetProcess`, `CloseTargetProcess`, `ScanMemoryForValue`, `FilterIncreasedValues`, `FilterExactValue`, `ReadMemoryValue`, `WriteMemorySingleValue`, `WriteMemoryValue`.
     - Поиск PID целевого процесса по имени (`CreateToolhelp32Snapshot`, `Process32FirstW`/`Process32NextW`) и открытие дескриптора (`OpenProcess`).
     - Сканирование выделенных и читаемых регионов памяти (`MEM_COMMIT`, без `PAGE_GUARD` и `PAGE_NOACCESS`) через `VirtualQueryEx` и `ReadProcessMemory` для поиска 4-байтовых значений (`DWORD`).
     - Итеративная фильтрация кандидатов по увеличению значения (по принципу Cheat Engine — например, для поиска и изменения счётчика игр в классическом `Minesweeper.exe`).
     - Запись нового значения в память процесса (`WriteProcessMemory`) с временным снятием защиты страницы при необходимости (`VirtualProtectEx`).
   - **GUI-клиент `WindowsProject4`:**
     - **Статический (неявный) импорт** — подключение `Dll_Project4.lib` на этапе компоновки.
     - **Динамический (явный) импорт** — выбор `.dll` во время работы программы через стандартный диалог (`GetOpenFileNameW`), загрузка через `LoadLibraryW`, получение адресов функций через `GetProcAddress` и выгрузка через `FreeLibrary`.
     - Таблица найденных адресов (`ListView`), кнопки сканирования, фильтрации увеличенных значений, записи нового значения по выбранному адресу и закрытия процесса.

2. **Утилита системной информации** — [`GetSystemInfo/`](lab4-dll-memory-scanner/GetSystemInfo/) (`GetSystemInfo.sln`)
   - Консольная программа, отображающая архитектуру и число логических ядер процессора, размер страницы памяти, границы пользовательского адресного пространства, гранулярность выделения, маску активных процессоров и статус физической/виртуальной памяти (`GetSystemInfo`, `GlobalMemoryStatusEx`).

> **Примечание:** для доступа к памяти некоторых процессов может потребоваться запуск от имени администратора. Разрядность сборки (`x64` или `x86`) должна соответствовать целевому процессу.

---

### Лабораторная работа №5 — Многопоточная обработка изображений и синхронизация потоков

**Папка:** [`lab5-multithreaded-image/`](lab5-multithreaded-image/) (`WindowsProject5.sln`)

WinAPI + GDI+ приложение, демонстрирующее параллельное восстановление размытого изображения пулом рабочих потоков с измерением производительности.

**Реализовано:**
- Загрузка изображений (`PNG`, `JPG`, `BMP`, `GIF`) через `GetOpenFileNameW` и `Gdiplus::Bitmap`.
- Предварительное размытие изображения (уменьшение в 10 раз с билинейной интерполяцией и обратное масштабирование) и отображение размытой версии в окне.
- Разбиение изображения на независимые блоки **64×64 пикселя** и постановка задач в потокобезопасную очередь `TaskQueue` (`std::mutex`, `std::condition_variable`, `std::lock_guard`, `std::unique_lock`).
- Пул из **16 рабочих потоков** (`CreateThread`), параллельно копирующих чёткие блоки из оригинала в рабочее изображение под защитой мьютекса (`g_imageMutex`) и вызывающих точечную перерисовку области (`InvalidateRect`).
- Атомарный подсчёт оставшихся задач (`std::atomic`) и безопасное асинхронное уведомление главного GUI-потока о завершении через `PostMessageW(WM_PROCESSING_DONE)`.
- Профилирование через высокоточный таймер (`QueryPerformanceCounter` / `QueryPerformanceFrequency`): по завершении выводится общее время обработки, число задач и статистика чистого рабочего времени и числа обработанных блоков для каждого потока.


---

## Требования и сборка

### Требования
- **ОС:** Windows 10 / 11 (x64)
- **IDE:** Microsoft Visual Studio 2022 (набор инструментов **MSVC v143**)
- **SDK:** Windows 10/11 SDK (`10.0`)

### Инструкция по сборке
1. Откройте нужный файл решения (`.sln`) в Visual Studio 2022.
2. Выберите платформу **`x64`** и конфигурацию **`Debug`** или **`Release`**.
3. Выполните сборку (**Build → Build Solution** или `Ctrl + Shift + B`) и запустите проект (`F5` / `Ctrl + F5`).
4. Для **ЛР 4 (`MemoryScanner/WindowsProject4.sln`)** собирайте решение целиком — `WindowsProject4` зависит от проекта `Dll_Project4`, и сборка автоматически создаст `Dll_Project4.dll` и `Dll_Project4.lib` рядом с `WindowsProject4.exe`.
