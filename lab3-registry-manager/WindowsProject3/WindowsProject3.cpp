#include <windows.h>
#include <commctrl.h>
#include <string>
#include <sstream>
#include <iomanip>
#include <aclapi.h>
#include <sddl.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "advapi32.lib")

#define IDC_COMBO_HIVE 101
#define IDC_EDIT_PATH 102
#define IDC_EDIT_VALUE_NAME 103
#define IDC_EDIT_VALUE_DATA 104
#define IDC_BTN_CREATE 105
#define IDC_BTN_FIND 107
#define IDC_BTN_DELETE 108
#define IDC_BTN_PERMISSIONS 109
#define IDC_BTN_SIZE 110
#define IDC_LISTVIEW 111
#define IDC_RADIO_SZ 112
#define IDC_RADIO_DWORD 113
#define IDC_STATIC_INFO 114
#define IDC_RADIO_DELETE_VALUE 116
#define IDC_RADIO_DELETE_KEY 117
#define IDC_BTN_SET_PERMISSIONS 118
#define IDC_COMBO_ACCESS_LEVEL 119
#define IDC_EDIT_TARGET_SID 120
#define IDC_COMBO_ACCESS_MODE 121

HWND g_hwndComboAccessLevel, g_hwndEditTargetSID, g_hwndComboAccessMode;
HWND g_hwndComboHive, g_hwndEditPath, g_hwndEditValueName, g_hwndEditValueData;
HWND g_hwndListView, g_hwndRadioSZ, g_hwndRadioDWORD, g_hwndStaticInfo;
HWND g_hwndRadioDeleteValue, g_hwndRadioDeleteKey;
HINSTANCE g_hInst;

struct HiveInfo {
    const wchar_t* name;
    HKEY hkey;
};

HiveInfo g_hives[] = {
    {L"HKEY_CURRENT_USER", HKEY_CURRENT_USER},
    {L"HKEY_LOCAL_MACHINE", HKEY_LOCAL_MACHINE},
    {L"HKEY_CLASSES_ROOT", HKEY_CLASSES_ROOT},
    {L"HKEY_USERS", HKEY_USERS},
    {L"HKEY_CURRENT_CONFIG", HKEY_CURRENT_CONFIG}
};

HKEY GetSelectedHive() {
    int idx = (int)SendMessage(g_hwndComboHive, CB_GETCURSEL, 0, 0);
    return (idx >= 0 && idx < 5) ? g_hives[idx].hkey : HKEY_CURRENT_USER;
}

std::wstring GetPath() {
    wchar_t buffer[512];
    GetWindowText(g_hwndEditPath, buffer, 512);
    return buffer;
}

void ClearListView() {
    ListView_DeleteAllItems(g_hwndListView);
}
void AddListViewItem(const wchar_t* col1, const wchar_t* col2) {
    LVITEM lvi = { 0 };
    lvi.mask = LVIF_TEXT;
    lvi.iItem = ListView_GetItemCount(g_hwndListView);
    lvi.iSubItem = 0;
    lvi.pszText = (LPWSTR)col1;

    int index = ListView_InsertItem(g_hwndListView, &lvi);
    ListView_SetItemText(g_hwndListView, index, 1, (LPWSTR)col2);
}

//Discretionary Access Control List - список, который определяет, кто и что может делать с объектом
// Access Control Entry
void ShowPermissions() {
    HKEY hKey;
    std::wstring path = GetPath();
    HKEY rootKey = GetSelectedHive();

    PSECURITY_DESCRIPTOR pSD = NULL;

    // 1. открываем правом чтения
    LONG result = RegOpenKeyEx(rootKey, path.c_str(), 0, READ_CONTROL, &hKey);
    if (result != ERROR_SUCCESS) {
        MessageBox(NULL, L"Ошибка открытия", L"Ошибка", MB_OK);
        return;
    }

    ClearListView();

    DWORD secDescSize = 0;
    RegGetKeySecurity(
        hKey,
        DACL_SECURITY_INFORMATION,  // запрашиваем инфу о без
        NULL,                       // Указатель на буфер, который получает копию запрошенного дескриптора безопасности.
        &secDescSize);              // возвр размер

    if (secDescSize) pSD = (PSECURITY_DESCRIPTOR)LocalAlloc(LPTR, secDescSize);
    result = RegGetKeySecurity(hKey, DACL_SECURITY_INFORMATION, pSD, &secDescSize);
    

    if (result == ERROR_SUCCESS && pSD) {
        PACL pDacl = NULL;
        BOOL daclPresent = FALSE, daclDefaulted = FALSE;


        //pDacl - адрес ACL внутри дескр       //out есть ли DACL? цказатель // DACL по умолчанию ?
        if (GetSecurityDescriptorDacl(pSD, &daclPresent, &pDacl, &daclDefaulted) && daclPresent && pDacl) { //!!!!!!!!! доступ разрешён ВСЕМ! 
//daclDefaulted - DACL унаследован или создан системой по умолчанию?  DACL был явно установлен программой/администратором? 
            //Обычно этот параметр не важен, но полезен для аудита.


            ACL_SIZE_INFORMATION aclSize = {};
            GetAclInformation(
                pDacl,              //Указатель на список ACL
                &aclSize,           //буфер для получения запрошенной информации
                sizeof(aclSize),    // размер буфера
                AclSizeInformation); // кол-во записей, кол-во байтов в списке, кол-во неиспользуемых

            wchar_t info[256];
            swprintf_s(info, L"Найдено записей контроля доступа (ACE): %lu", aclSize.AceCount);
            SetWindowText(g_hwndStaticInfo, info);

            auto trim_list = [](const std::wstring& s) -> std::wstring {
                if (s.size() >= 2 && s.substr(s.size() - 2) == L", ") return s.substr(0, s.size() - 2);
                return s.empty() ? L"—" : s;
                };

            for (DWORD i = 0; i < aclSize.AceCount; i++) {
                LPVOID pAce = nullptr;
                if (!GetAce(pDacl, i, &pAce) || pAce == nullptr) continue;

                ACE_HEADER* pAceHeader = (ACE_HEADER*)pAce;
                std::wstring entryType;
                PSID pSid = nullptr;
                ACCESS_MASK mask = 0;
                if ((*pAceHeader).AceType == ACCESS_ALLOWED_ACE_TYPE) {
                    entryType = L"ALLOW";
                    ACCESS_ALLOWED_ACE* pAllowAce = (ACCESS_ALLOWED_ACE*)pAce;
                    mask = pAllowAce->Mask;
                    pSid = (PSID) & (pAllowAce->SidStart);
                }
                else if ((*pAceHeader).AceType == ACCESS_DENIED_ACE_TYPE) {
                    entryType = L"DENY";
                    ACCESS_DENIED_ACE* pDenyAce = (ACCESS_DENIED_ACE*)pAce;
                    mask = pDenyAce->Mask;  
                    pSid = (PSID) & (pDenyAce->SidStart);
                }
                else continue; 

                std::wstring principal = L"(неизвестно)";

                LPWSTR stringSid = NULL;
                ConvertSidToStringSid(pSid, &stringSid);

                wchar_t accountName[256] = L"", domainName[256] = L"";
                DWORD accountSize = 256, domainSize = 256;
                SID_NAME_USE sidType;
                if (LookupAccountSid(NULL, pSid, accountName, &accountSize, domainName, &domainSize, &sidType)) {
                    if (wcslen(domainName) > 0) principal = std::wstring(domainName) + L"\\" + accountName;
                    else principal = accountName;
                }
                else if (stringSid) principal = stringSid;
                if (stringSid) LocalFree(stringSid);

                std::wstring composite;
                if ((mask & KEY_ALL_ACCESS) == KEY_ALL_ACCESS) composite += L"ALL_ACCESS, ";
                if ((mask & KEY_READ) == KEY_READ)             composite += L"READ, "; // == KEY_EXECUTE
                if ((mask & KEY_WRITE) == KEY_WRITE)           composite += L"WRITE, ";

                std::wstring specific;
                if (mask & DELETE)                 specific += L"DELETE, ";
                if (mask & READ_CONTROL)           specific += L"READ_CONTROL, ";
                if (mask & WRITE_DAC)              specific += L"WRITE_DAC, ";
                if (mask & WRITE_OWNER)            specific += L"WRITE_OWNER, ";
                if (mask & KEY_QUERY_VALUE)        specific += L"QUERY_V, ";
                if (mask & KEY_SET_VALUE)          specific += L"SET_V, ";
                if (mask & KEY_CREATE_SUB_KEY)     specific += L"CREATE_S_K, ";
                if (mask & KEY_ENUMERATE_SUB_KEYS) specific += L"ENUMERATE_S_K, ";
                if (mask & KEY_NOTIFY)             specific += L"NOTIFY, ";
                if (mask & KEY_CREATE_LINK)        specific += L"CREATE_LINK, ";

                wchar_t hexMask[32];
                swprintf_s(hexMask, L"0x%08lX", (unsigned long)mask);

                std::wstring rightsSummary = entryType + L"   " + trim_list(composite) + L" | " L"Спец: " + trim_list(specific);

                AddListViewItem(principal.c_str(), rightsSummary.c_str());
            }
        }
        else AddListViewItem(L"Информация", L"DACL -");
    }

    if (pSD) LocalFree(pSD);
    RegCloseKey(hKey);
}

void SetKeyPermissions() {
    std::wstring path = GetPath();
    HKEY rootKey = GetSelectedHive();

    wchar_t sidInput[256];
    GetWindowText(g_hwndEditTargetSID, sidInput, 256);

    if (wcslen(sidInput) == 0) {
        MessageBox(NULL, L"Укажите SID/имя", L"Ошибка", MB_OK | MB_ICONWARNING);
        return;
    }

    PSID pSid = NULL;
    DWORD sidSize = SECURITY_MAX_SID_SIZE;
    pSid = (PSID)LocalAlloc(LPTR, sidSize);
    wchar_t domainName[256];
    DWORD domainSize = 256;
    SID_NAME_USE sidType;

    if (!LookupAccountName(NULL, sidInput, pSid, &sidSize, domainName, &domainSize, &sidType)) {
        LocalFree(pSid);
        pSid = NULL;
        if (!ConvertStringSidToSid(sidInput, &pSid)) {
            MessageBox(NULL, L"Неверный SID/имя", L"Ошибка", MB_OK | MB_ICONERROR);
            return;
        }
    }

    int accessIdx = (int)SendMessage(g_hwndComboAccessLevel, CB_GETCURSEL, 0, 0);
    ACCESS_MASK permissions;

    switch (accessIdx) {
    case 0: permissions = KEY_ALL_ACCESS; break;
    case 1: permissions = KEY_READ; break;
    case 2: permissions = KEY_WRITE; break;
    case 3: permissions = KEY_READ | KEY_WRITE; break;
    case 4: permissions = KEY_QUERY_VALUE; break;
    case 5: permissions = KEY_SET_VALUE; break;
    case 6: permissions = KEY_CREATE_SUB_KEY; break;
    case 7: permissions = KEY_ENUMERATE_SUB_KEYS; break;
    case 8: permissions = DELETE; break;
    case 9: permissions = WRITE_DAC; break;
    default: permissions = KEY_ALL_ACCESS;
    }

    int modeIdx = (int)SendMessage(g_hwndComboAccessMode, CB_GETCURSEL, 0, 0);
    ACCESS_MODE accessMode = (modeIdx == 1) ? DENY_ACCESS : GRANT_ACCESS;

    HKEY hKey;
    LONG result = RegOpenKeyEx(rootKey, path.c_str(), 0, WRITE_DAC | READ_CONTROL, &hKey);

    if (result != ERROR_SUCCESS) {
        wchar_t msg[256];
        swprintf_s(msg, L"Не удалось открыть ключ: %ld\nВозможно, недостаточно прав.", result);
        MessageBox(NULL, msg, L"Ошибка", MB_OK | MB_ICONERROR);
        LocalFree(pSid);
        return;
    }

    DWORD secDescSize = 0;
    RegGetKeySecurity(hKey, DACL_SECURITY_INFORMATION, NULL, &secDescSize);

    PSECURITY_DESCRIPTOR pOldSD = NULL;
    PACL pOldDacl = NULL;

    if (secDescSize > 0) {
        pOldSD = (PSECURITY_DESCRIPTOR)LocalAlloc(LPTR, secDescSize);
        if (RegGetKeySecurity(hKey, DACL_SECURITY_INFORMATION, pOldSD, &secDescSize) == ERROR_SUCCESS) {
            BOOL daclPresent = FALSE, daclDefaulted = FALSE;
            GetSecurityDescriptorDacl(pOldSD, &daclPresent, &pOldDacl, &daclDefaulted);
        }
    }

    EXPLICIT_ACCESS ea = { 0 };
    ea.grfAccessPermissions = permissions;       //KEY_ALL_ACCESS, KEY_READ,
    ea.grfAccessMode = accessMode;               // DENY_ACCESS
    ea.grfInheritance = NO_INHERITANCE;          // наследование
    ea.Trustee.TrusteeForm = TRUSTEE_IS_SID;     // учетная запись по sid
    ea.Trustee.TrusteeType = TRUSTEE_IS_UNKNOWN; // пользователь/группа
    ea.Trustee.ptstrName = (LPWSTR)pSid;         // sid

    PACL pNewDacl = NULL;
    DWORD aclResult = SetEntriesInAcl(
        1,          //количество новых ace
        &ea,        //EXPLICIT_ACCESS
        pOldDacl,   // старый список
        &pNewDacl); // новый DACL

    if (aclResult != ERROR_SUCCESS) {
        MessageBox(NULL, L"Ошибка создания нового ACL", L"Ошибка", MB_OK | MB_ICONERROR);
        RegCloseKey(hKey);
        if (pOldSD) LocalFree(pOldSD);
        LocalFree(pSid); //чтобы освободить возвращенный буфер.
        return;
    }

    PSECURITY_DESCRIPTOR pNewSD = (PSECURITY_DESCRIPTOR)LocalAlloc(LPTR, SECURITY_DESCRIPTOR_MIN_LENGTH);
    InitializeSecurityDescriptor(pNewSD, SECURITY_DESCRIPTOR_REVISION);
    SetSecurityDescriptorDacl(pNewSD, TRUE, pNewDacl, FALSE);

    // принимаем !!!
    result = RegSetKeySecurity(hKey, DACL_SECURITY_INFORMATION, pNewSD);

    RegCloseKey(hKey);

    if (result == ERROR_SUCCESS) {
        wchar_t msg[512];
        const wchar_t* modeStr = (accessMode == DENY_ACCESS) ? L"ЗАПРЕЩЕНЫ" : L"РАЗРЕШЕНЫ";
        swprintf_s(msg, L"Права успешно установлены!\n\n%s для: %s", modeStr, sidInput);
        MessageBox(NULL, msg, L"Успех", MB_OK | MB_ICONINFORMATION);
        ShowPermissions(); 
    }
    else {
        wchar_t msg[256];
        swprintf_s(msg, L"Ошибка установки прав: %ld", result);
        MessageBox(NULL, msg, L"Ошибка", MB_OK | MB_ICONERROR);
    }

    LocalFree(pNewSD);
    LocalFree(pNewDacl);
    if (pOldSD) LocalFree(pOldSD);
    LocalFree(pSid);
}


std::wstring FileTimeToString(const FILETIME& ft) {
    SYSTEMTIME stUTC, stLocal;

    FileTimeToSystemTime(&ft, &stUTC);

    if (!SystemTimeToTzSpecificLocalTime(NULL, &stUTC, &stLocal)) stLocal = stUTC;

    wchar_t buffer[256];
    swprintf_s(buffer, L"%02d.%02d.%04d %02d:%02d:%02d", stLocal.wDay, stLocal.wMonth, stLocal.wYear, stLocal.wHour, stLocal.wMinute, stLocal.wSecond);

    return buffer;
}

void FindKey() {
    HKEY hKey;
    std::wstring path = GetPath();
    HKEY rootKey = GetSelectedHive();

    LONG result = RegOpenKeyEx(
        rootKey,        // раздел
        path.c_str(),   // подраздел
        0,              // можно добавить ссылку
        KEY_READ,       // права доступа
        &hKey           // дескр
    );

    if (result == ERROR_SUCCESS) {
        ClearListView();

        DWORD subKeyCount, maxSubKeyLen;
        DWORD valueCount, maxValueNameLen, maxValueLen;
        FILETIME lastWriteTime;

        //общее число значений
        result = RegQueryInfoKey(
            hKey,               // дескр
            NULL,               // lpClass
            NULL,               // lpcchClass размер
            NULL,               // зарезервировано
            &subKeyCount,       // количество подразделов
            &maxSubKeyLen,      // макс. длина имени подраздела
            NULL,               // макс. длина класса подраздела
            &valueCount,        // количество параметров
            &maxValueNameLen,   // макс. длина имени параметра
            &maxValueLen,       // макс. размер данных параметра
            NULL,               // размер дескриптора безопасности
            &lastWriteTime      // время последней записи
        );

        if (result == ERROR_SUCCESS) {
            std::wstring lastModified = FileTimeToString(lastWriteTime);

            wchar_t info[512];
            swprintf_s(info, L"Найден ключ: %d подразделов, %d параметров | Последнее изменение: %s",
                subKeyCount, valueCount, lastModified.c_str());
            SetWindowText(g_hwndStaticInfo, info);

            for (DWORD i = 0; i < valueCount; i++) {
                wchar_t valueName[256];
                DWORD valueNameSize = 256;
                DWORD valueType;
                BYTE valueData[1024];
                DWORD valueDataSize = 1024;

                // перечисляет параметры по индексу
                result = RegEnumValue(
                    hKey,               // дескр
                    i,                  // индекс параметра. равен нулю для первого вызова
                    valueName,          // имя параметра
                    &valueNameSize,     // размер имени/ Имена значений реестра ограничены 32 767 байтами. буфера выделенный 
                    NULL,               // зарезервировано
                    &valueType,         // тип данных
                    valueData,          // данные параметра
                    &valueDataSize      // размер  данных
                );

                if (result == ERROR_SUCCESS) {
                    std::wstringstream valss;
                    if (valueType == REG_SZ) valss << (wchar_t*)valueData;
                    else if (valueType == REG_DWORD) {
                        DWORD val = *(DWORD*)valueData;
                        valss << L"0x" << std::hex << std::uppercase << val << L" (" << std::dec << val << L")";
                    }

                    std::wstring typeStr;
                    switch (valueType) {
                    case REG_SZ: typeStr = L"REG_SZ"; break;
                    case REG_DWORD: typeStr = L"REG_DWORD"; break;
                    default: typeStr = L"REG_UNKNOWN"; break;
                    }

                    std::wstring name = valueName;
                    if (name.empty()) name = L"(Default)";

                    std::wstring display = typeStr + L": " + valss.str();
                    AddListViewItem(name.c_str(), display.c_str());
                }
            }

            if (subKeyCount > 0) {
                AddListViewItem(L"", L"");
                AddListViewItem(L"    ПОДРАЗДЕЛЫ    ", L"");

                for (DWORD i = 0; i < min(subKeyCount, 20); i++) {
                    wchar_t subKeyName[256];
                    DWORD subKeyNameSize = 256;
                    FILETIME ftLastWriteTime;

                    result = RegEnumKeyEx(
                        hKey,             //дескриптор
                        i,                // индекс
                        subKeyName,       // имя
                        &subKeyNameSize,  // размер
                        NULL,             // зарезерв
                        NULL,             // класс
                        NULL,             // размер класса
                        &ftLastWriteTime); // время изменения

                    if (result == ERROR_SUCCESS) {
                        std::wstring timeStr = FileTimeToString(ftLastWriteTime);
                        std::wstring display = L"[Подраздел] Изменен: " + timeStr;
                        AddListViewItem(subKeyName, display.c_str());
                    }
                }
            }
        }

        RegCloseKey(hKey);
    }
    else {
        ClearListView();
        wchar_t msg[256];
        swprintf_s(msg, L"Ключ не найден (код: %ld)", result);
        SetWindowText(g_hwndStaticInfo, msg);
        MessageBox(NULL, msg, L"Ошибка", MB_OK | MB_ICONWARNING);
    }
}

void CreateOrModifyKey() {
    HKEY hKey;
    std::wstring path = GetPath();
    HKEY rootKey = GetSelectedHive();

    LONG result = RegCreateKeyEx(
        rootKey,                  // дескр откр раздела
        path.c_str(),             // подраздел
        0,                        // зарезервировано 
        NULL,                     // класс
        REG_OPTION_NON_VOLATILE,  // dwOptions  сохраняется после перезагрузки/ сохр на диске(файл)
        KEY_WRITE,                // права
        NULL,                     // наследование
        &hKey,                    // дескр
        NULL                      // отк / создан
    );

    if (result == ERROR_SUCCESS) {
        wchar_t valueName[256] = L"";
        wchar_t valueData[512] = L"";
        GetWindowText(g_hwndEditValueName, valueName, 256);
        GetWindowText(g_hwndEditValueData, valueData, 512);

        if (wcslen(valueName) > 0) {
            bool isDWORD = SendMessage(g_hwndRadioDWORD, BM_GETCHECK, 0, 0) == BST_CHECKED;

            if (isDWORD) {
                DWORD dwValue = wcstoul(valueData, NULL, 0);
                result = RegSetValueEx(
                    hKey,               // дескр
                    valueName,          // имя параметра
                    0,                  // зарезервировано
                    REG_DWORD,          // тип данных - 32-битное число
                    (BYTE*)&dwValue,    // данные 
                    sizeof(DWORD)       // размер данных - 4 байта
                );
            }
            else { // REG_SZ - строка null-terminated
                result = RegSetValueEx(hKey, valueName, 0, REG_SZ, (BYTE*)valueData, (DWORD)((wcslen(valueData) + 1) * sizeof(wchar_t)));
            }
        }

        RegCloseKey(hKey);
        if (result == ERROR_SUCCESS) {
            FindKey();
        }
        else {
            wchar_t msg[512];
            swprintf_s(msg, L"Ключ создан, но значения не записаны.\nКод: %ld\n"
                L"Ошибка...", result);
            MessageBox(NULL, msg, L"Внимание", MB_OK | MB_ICONWARNING);
        }

    }
    else {
        wchar_t msg[256];
        swprintf_s(msg, L"Ключ не создан: %ld", result);
        MessageBox(NULL, msg, L"Ошибка", MB_OK | MB_ICONERROR);
    }
}

void DeleteKey() {
    std::wstring path = GetPath();
    HKEY rootKey = GetSelectedHive();

    wchar_t valueName[256];
    GetWindowText(g_hwndEditValueName, valueName, 256);

    bool deleteValue = (SendMessage(g_hwndRadioDeleteValue, BM_GETCHECK, 0, 0) == BST_CHECKED);

    if (deleteValue && wcslen(valueName) > 0) {
        wchar_t msg[512];
        swprintf_s(msg, L"УДАЛИТЬ ЗНАЧЕНИЕ?\n\nИмя: %s\nПуть: %s", valueName, path.c_str());

        int response = MessageBox(NULL, msg, L"Подтверждение удаления значения", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);

        if (response == IDYES) {
            HKEY hKey;
            LONG result = RegOpenKeyEx(rootKey, path.c_str(), 0, KEY_SET_VALUE, &hKey);

            if (result == ERROR_SUCCESS) {
                result = RegDeleteValue(hKey, valueName);
                RegCloseKey(hKey);

                if (result == ERROR_SUCCESS) FindKey();
                else {
                    wchar_t errMsg[256];
                    swprintf_s(errMsg, L"Ошибка удаления значения: %ld", result);
                    MessageBox(NULL, errMsg, L"Ошибка", MB_OK | MB_ICONERROR);
                }
            }
            else {
                wchar_t errMsg[256];
                swprintf_s(errMsg, L"Ошибка открытия ключа: %ld", result);
                MessageBox(NULL, errMsg, L"Ошибка", MB_OK | MB_ICONERROR);
            }
        }
    }
    else {
        wchar_t msg[512];
        swprintf_s(msg, L"УДАЛИТЬ РАЗДЕЛ?\n\nПуть: %s\n\n", path.c_str());

        int response = MessageBox(NULL, msg, L"Удаление раздела", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);

        if (response == IDYES) {
            LONG result = RegDeleteTree(rootKey, path.c_str());

            if (result == ERROR_SUCCESS) {
                ClearListView();
                SetWindowText(g_hwndStaticInfo, L"Раздел удалён");
            }
            else {
                wchar_t errMsg[256];
                swprintf_s(errMsg, L"Ошибка удаления раздела: %ld\n\n", result);
                MessageBox(NULL, errMsg, L"Ошибка", MB_OK | MB_ICONERROR);
            }
        }
    }
}


void GetRegistrySize() {
    ClearListView();
    const wchar_t* registryFiles[] = {
        L"C:\\Windows\\System32\\config\\SYSTEM",
        L"C:\\Windows\\System32\\config\\SOFTWARE",
        L"C:\\Windows\\System32\\config\\SECURITY",
        L"C:\\Windows\\System32\\config\\SAM",
        L"C:\\Windows\\System32\\config\\DEFAULT",
        L"C:\\Windows\\System32\\config\\COMPONENTS",
        L"C:\\Windows\\System32\\config\\DRIVERS",
        L"C:\\Windows\\System32\\config\\ELAM",
        L"C:\\Windows\\System32\\config\\BCD-Template",
        L"C:\\Windows\\System32\\config\\BBI",
        L"C:\\Users\\%USERNAME%\\NTUSER.DAT",
        L"C:\\Users\\%USERNAME%\\AppData\\Local\\Microsoft\\Windows\\UsrClass.dat"
    };

    ULONGLONG totalSize = 0;
    AddListViewItem(L"    ФАЙЛЫ РЕЕСТРА    ", L"");

    for (int i = 0; i < 12; i++) {
        wchar_t filePath[MAX_PATH];
        ExpandEnvironmentStringsW(registryFiles[i], filePath, MAX_PATH);

        WIN32_FILE_ATTRIBUTE_DATA fileInfo;
        if (GetFileAttributesEx(filePath, GetFileExInfoStandard, &fileInfo)) {
            ULONGLONG fileSize = ((ULONGLONG)fileInfo.nFileSizeHigh << 32) | fileInfo.nFileSizeLow;
            totalSize += fileSize;

            wchar_t sizeBuf[128];
            swprintf_s(sizeBuf, L"%.f КБ", fileSize / 1024.0);

            const wchar_t* fileName = wcsrchr(filePath, L'\\');
            fileName = fileName ? fileName + 1 : filePath;
            AddListViewItem(fileName, sizeBuf);
        }
    }

    AddListViewItem(L"", L"");

    wchar_t totalBuf[128];
    swprintf_s(totalBuf, L"%.2f МБ", totalSize / (1024.0 * 1024.0));

    wchar_t info[256];
    swprintf_s(info, L"Общий размер реестра: %s", totalBuf);
    SetWindowText(g_hwndStaticInfo, info);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_BTN_CREATE:
            CreateOrModifyKey();
            break;
        case IDC_BTN_FIND:
            FindKey();
            break;
        case IDC_BTN_DELETE:
            DeleteKey();
            break;
        case IDC_BTN_PERMISSIONS:
            ShowPermissions();
            break;
        case IDC_BTN_SET_PERMISSIONS:
            SetKeyPermissions();
            break;
        case IDC_BTN_SIZE:
            GetRegistrySize();
            break;
        }
        break;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    g_hInst = hInstance;

    INITCOMMONCONTROLSEX icex;
    icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icex.dwICC = ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icex);

    WNDCLASS wc = { 0 };
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"Registr";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClass(&wc);

    HWND hwnd = CreateWindowEx(0, L"Registr", L"РЕЕСТР", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 750, 700, NULL, NULL, hInstance, NULL);

    CreateWindow(L"STATIC", L"Корневой раздел:", WS_VISIBLE | WS_CHILD, 10, 10, 125, 20, hwnd, NULL, hInstance, NULL);

    g_hwndComboHive = CreateWindow(L"COMBOBOX", NULL, WS_VISIBLE | WS_CHILD | CBS_DROPDOWNLIST, 140, 10, 220, 200, hwnd, (HMENU)IDC_COMBO_HIVE, hInstance, NULL);

    for (int i = 0; i < 5; i++) {
        SendMessage(g_hwndComboHive, CB_ADDSTRING, 0, (LPARAM)g_hives[i].name);
    }
    SendMessage(g_hwndComboHive, CB_SETCURSEL, 0, 0);

    CreateWindow(L"STATIC", L"Путь к ключу:", WS_VISIBLE | WS_CHILD, 10, 40, 125, 20, hwnd, NULL, hInstance, NULL);
    g_hwndEditPath = CreateWindow(L"EDIT", L"SOFTWARE\\TestKey", WS_VISIBLE | WS_CHILD | WS_BORDER | ES_AUTOHSCROLL, 140, 40, 590, 20, hwnd, (HMENU)IDC_EDIT_PATH, hInstance, NULL);


    CreateWindow(L"STATIC", L"Имя параметра:", WS_VISIBLE | WS_CHILD, 10, 70, 125, 20, hwnd, NULL, hInstance, NULL);
    g_hwndEditValueName = CreateWindow(L"EDIT", L"TestValue", WS_VISIBLE | WS_CHILD | WS_BORDER | ES_AUTOHSCROLL, 140, 70, 300, 20, hwnd, (HMENU)IDC_EDIT_VALUE_NAME, hInstance, NULL);


    CreateWindow(L"STATIC", L"Значение:", WS_VISIBLE | WS_CHILD, 10, 100, 125, 20, hwnd, NULL, hInstance, NULL);
    g_hwndEditValueData = CreateWindow(L"EDIT", L"Test Data", WS_VISIBLE | WS_CHILD | WS_BORDER | ES_AUTOHSCROLL, 140, 100, 300, 20, hwnd, (HMENU)IDC_EDIT_VALUE_DATA, hInstance, NULL);


    CreateWindow(L"BUTTON", L"Тип данных", WS_VISIBLE | WS_CHILD | BS_GROUPBOX, 450, 65, 280, 60, hwnd, NULL, hInstance, NULL);
    g_hwndRadioSZ = CreateWindow(L"BUTTON", L"REG_SZ", WS_VISIBLE | WS_CHILD | BS_AUTORADIOBUTTON | WS_GROUP, 460, 85, 130, 20, hwnd, (HMENU)IDC_RADIO_SZ, hInstance, NULL);
    g_hwndRadioDWORD = CreateWindow(L"BUTTON", L"REG_DWORD", WS_VISIBLE | WS_CHILD | BS_AUTORADIOBUTTON, 595, 85, 130, 20, hwnd, (HMENU)IDC_RADIO_DWORD, hInstance, NULL);
    SendMessage(g_hwndRadioSZ, BM_SETCHECK, BST_CHECKED, 0);


    CreateWindow(L"BUTTON", L"УДАЛИТЬ?", WS_VISIBLE | WS_CHILD | BS_GROUPBOX, 450, 130, 280, 60, hwnd, NULL, hInstance, NULL);
    g_hwndRadioDeleteValue = CreateWindow(L"BUTTON", L"Значение", WS_VISIBLE | WS_CHILD | BS_AUTORADIOBUTTON | WS_GROUP, 460, 150, 130, 20, hwnd, (HMENU)IDC_RADIO_DELETE_VALUE, hInstance, NULL);
    g_hwndRadioDeleteKey = CreateWindow(L"BUTTON", L"Раздел", WS_VISIBLE | WS_CHILD | BS_AUTORADIOBUTTON, 595, 150, 130, 20, hwnd, (HMENU)IDC_RADIO_DELETE_KEY, hInstance, NULL);
    SendMessage(g_hwndRadioDeleteKey, BM_SETCHECK, BST_CHECKED, 0);


    CreateWindow(L"BUTTON", L"Создать", WS_VISIBLE | WS_CHILD, 10, 135, 130, 30, hwnd, (HMENU)IDC_BTN_CREATE, hInstance, NULL);
    CreateWindow(L"BUTTON", L"Найти", WS_VISIBLE | WS_CHILD, 150, 135, 130, 30, hwnd, (HMENU)IDC_BTN_FIND, hInstance, NULL);
    CreateWindow(L"BUTTON", L"Удалить", WS_VISIBLE | WS_CHILD, 290, 135, 130, 30, hwnd, (HMENU)IDC_BTN_DELETE, hInstance, NULL);
    CreateWindow(L"BUTTON", L"Права доступа", WS_VISIBLE | WS_CHILD, 10, 175, 130, 30, hwnd, (HMENU)IDC_BTN_PERMISSIONS, hInstance, NULL);
    CreateWindow(L"BUTTON", L"Размер реестра", WS_VISIBLE | WS_CHILD, 150, 175, 130, 30, hwnd, (HMENU)IDC_BTN_SIZE, hInstance, NULL);
   
    
    CreateWindow(L"BUTTON", L"Управление правами доступа", WS_VISIBLE | WS_CHILD | BS_GROUPBOX, 10, 215, 720, 90, hwnd, NULL, hInstance, NULL);
    CreateWindow(L"STATIC", L"SID/имя:", WS_VISIBLE | WS_CHILD,20, 235, 120, 20, hwnd, NULL, hInstance, NULL);
    g_hwndEditTargetSID = CreateWindow(L"EDIT", L"Users",WS_VISIBLE | WS_CHILD | WS_BORDER | ES_AUTOHSCROLL,145, 235, 225, 20, hwnd, (HMENU)IDC_EDIT_TARGET_SID, hInstance, NULL);
    CreateWindow(L"STATIC", L"Уровень доступа:", WS_VISIBLE | WS_CHILD, 20, 265, 120, 20, hwnd, NULL, hInstance, NULL);
        
    g_hwndComboAccessLevel = CreateWindow(L"COMBOBOX", NULL, WS_VISIBLE | WS_CHILD | CBS_DROPDOWNLIST, 145, 265, 225, 300, hwnd, (HMENU)IDC_COMBO_ACCESS_LEVEL, hInstance, NULL);
        

    SendMessage(g_hwndComboAccessLevel, CB_ADDSTRING, 0, (LPARAM)L"Полный доступ (ALL_ACCESS)");
    SendMessage(g_hwndComboAccessLevel, CB_ADDSTRING, 0, (LPARAM)L"Чтение (READ)");
    SendMessage(g_hwndComboAccessLevel, CB_ADDSTRING, 0, (LPARAM)L"Запись (WRITE)");
    SendMessage(g_hwndComboAccessLevel, CB_ADDSTRING, 0, (LPARAM)L"Чтение + Запись");
    SendMessage(g_hwndComboAccessLevel, CB_ADDSTRING, 0, (LPARAM)L"Чтение значений (QUERY_VALUE)");
    SendMessage(g_hwndComboAccessLevel, CB_ADDSTRING, 0, (LPARAM)L"Запись значений (SET_VALUE)");
    SendMessage(g_hwndComboAccessLevel, CB_ADDSTRING, 0, (LPARAM)L"Создание подразделов (CREATE_SUB_KEY)");
    SendMessage(g_hwndComboAccessLevel, CB_ADDSTRING, 0, (LPARAM)L"Перечисление подразделов (ENUMERATE)");
    SendMessage(g_hwndComboAccessLevel, CB_ADDSTRING, 0, (LPARAM)L"Удаление (DELETE)");
    SendMessage(g_hwndComboAccessLevel, CB_ADDSTRING, 0, (LPARAM)L"Изменение прав (WRITE_DAC)");
    SendMessage(g_hwndComboAccessLevel, CB_SETCURSEL, 0, 0);

    CreateWindow(L"STATIC", L"Режим:", WS_VISIBLE | WS_CHILD, 380, 235, 60, 20, hwnd, NULL, hInstance, NULL);
        
    g_hwndComboAccessMode = CreateWindow(L"COMBOBOX", NULL, WS_VISIBLE | WS_CHILD | CBS_DROPDOWNLIST, 440, 235, 130, 100, hwnd, (HMENU)IDC_COMBO_ACCESS_MODE, hInstance, NULL);
    SendMessage(g_hwndComboAccessMode, CB_ADDSTRING, 0, (LPARAM)L"Разрешить");
    SendMessage(g_hwndComboAccessMode, CB_ADDSTRING, 0, (LPARAM)L"Запретить");
    SendMessage(g_hwndComboAccessMode, CB_SETCURSEL, 0, 0);

    CreateWindow(L"BUTTON", L"УСТАНОВИТЬ ПРАВА", WS_VISIBLE | WS_CHILD, 380, 265, 345, 30, hwnd, (HMENU)IDC_BTN_SET_PERMISSIONS, hInstance, NULL);
    g_hwndStaticInfo = CreateWindow(L"STATIC", L"Готов к работе", WS_VISIBLE | WS_CHILD | SS_LEFT | WS_BORDER, 10, 315, 720, 25, hwnd, (HMENU)IDC_STATIC_INFO, hInstance, NULL);
    g_hwndListView = CreateWindow(WC_LISTVIEW, L"", WS_VISIBLE | WS_CHILD | WS_BORDER | LVS_REPORT | WS_HSCROLL | LVS_SINGLESEL, 10, 350, 720, 290, hwnd, (HMENU)IDC_LISTVIEW, hInstance, NULL);

    ListView_SetExtendedListViewStyle(g_hwndListView, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);


    LVCOLUMN lvc = { 0 };
    lvc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

    lvc.iSubItem = 0;
    lvc.pszText = (LPWSTR)L"Имя параметра / подраздела";
    lvc.cx = 250;
    ListView_InsertColumn(g_hwndListView, 0, &lvc);

    lvc.iSubItem = 1;
    lvc.pszText = (LPWSTR)L"Тип, значение";
    lvc.cx = 450;
    ListView_InsertColumn(g_hwndListView, 1, &lvc);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return (int)msg.wParam;
}