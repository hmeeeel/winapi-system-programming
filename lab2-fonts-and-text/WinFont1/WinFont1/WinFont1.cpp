#include <windows.h>
#include <string>

const int TABLE_ROWS = 15;
const int TABLE_COLS = 3;

struct Cell {
    std::wstring text;
    HFONT font;
    COLORREF textColor;
    COLORREF backgroundColor;
    UINT alignment;

    Cell() : text(L""),
        font(nullptr),
        textColor(RGB(0, 0, 0)),
        alignment(DT_LEFT) {
    }
};

Cell tableData[TABLE_ROWS][TABLE_COLS]; 
double rowBottomPositions[TABLE_ROWS];
double columnWidth;
SIZE windowSize = { 800, 600 };
POINT currentCell = { 0, 0 };
bool isEditing = false;


enum FontType {

    FONT_SYSTEM_DEFAULT,    

    FONT_HEIGHT_CELL_12,    
    FONT_HEIGHT_CHAR_12,          

    FONT_Consolas,         
    FONT_ROMAN,             
    FONT_Arial,       
    FONT_Script,            


    FONT_DRAFT,            
    FONT_PROOF,            
    FONT_NONANTIALIASED,        
    FONT_ANTIALIASED,         
    FONT_CLEARTYPE,        

    FONT_TIMES,   
    FONT_ARIAL, 

    FONT_ROTATE_180,
    FONT_COUNT
};

struct FontInfo {
    int    cHeight; 
    int    cWidth; 
    int    cEscapement; 
    int    cOrientation; 
    int    cWeight; 
    DWORD  bItalic; 
    DWORD  bUnderline; 
    DWORD  bStrikeOut; 
    DWORD  iCharSet; 
    DWORD  iOutPrecision;
    DWORD  iClipPrecision; 
    DWORD  iQuality; 
    DWORD  iPitchAndFamily; 
    LPCWSTR pszFaceName; 
    HFONT  handle;
};

FontInfo fonts[FONT_COUNT] = {
    {0, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, NULL, NULL},
    {12, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, NULL, NULL},
    {-12, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, NULL, NULL},
    {-12, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, NULL, NULL},
    {-12, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, VARIABLE_PITCH | FF_ROMAN, NULL, NULL},
    {-12, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, VARIABLE_PITCH | FF_SWISS, NULL, NULL},
    {-12, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_SCRIPT, NULL, NULL},
    {0, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DRAFT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, NULL, NULL},
    {0, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, PROOF_QUALITY,  DEFAULT_PITCH | FF_DONTCARE, NULL, NULL},
    {0, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, NULL, NULL},
    {0, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, NULL, NULL},
    {0, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,DEFAULT_PITCH | FF_DONTCARE, NULL, NULL},
    {36, 20, -30, -30, FW_BOLD, FALSE, TRUE, FALSE,DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,VARIABLE_PITCH | FF_ROMAN, L"Times New Roman", NULL},
    {36, 10, 25, 25, FW_BOLD, FALSE, TRUE, FALSE,DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,VARIABLE_PITCH | FF_SWISS, L"Arial", NULL},

    { -40, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_ONLY_PRECIS, CLIP_LH_ANGLES, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"a_CampusPrspDnSh", NULL },
};

LRESULT CALLBACK WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
void InitializeFonts();
void InitializeTableData();
void CleanupFonts();
void UpdateRowBottomPositions(HWND hWnd);
int CalculateRowHeight(HDC hdc, const Cell* cellRow);
void RedrawTable(HDC hdc);
void DrawCell(HDC hdc, int row, int col, bool isSelected);
RECT GetCellRect(int row, int col);
int FindColumn(int xPos);
int FindRow(int yPos);


int APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {

    WNDCLASS wc = {}; HWND hWnd; MSG msg;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"Lab2";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

    RegisterClass(&wc);

    HWND hwnd = CreateWindowEx( 0, L"Lab2", L"Таблица со шрифтами", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 800, 600, NULL, NULL, hInstance, NULL);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return (int)msg.wParam;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE: {
        InitializeFonts();
        InitializeTableData();
        return 0;
    }

    case WM_SIZE: {
        windowSize.cx = LOWORD(lParam); 
        windowSize.cy = HIWORD(lParam);
        columnWidth = (double)windowSize.cx / TABLE_COLS; 
        UpdateRowBottomPositions(hwnd);
        InvalidateRect(hwnd, NULL, TRUE);
        break;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RedrawTable(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_LBUTTONDOWN: {
        int xPos = LOWORD(lParam);
        int yPos = HIWORD(lParam);

        currentCell.x = FindColumn(xPos);
        currentCell.y = FindRow(yPos);

        isEditing = true;
        InvalidateRect(hwnd, NULL, TRUE);
        return 0;
    }

    case WM_CHAR: {
        if (isEditing) {
            Cell& cell = tableData[currentCell.y][currentCell.x];

            if (wParam == VK_BACK) {
                if (!cell.text.empty()) {
                    cell.text.pop_back();
                }
            }
            else if (wParam >= 32) { 
                cell.text += (wchar_t)wParam;
            }

            UpdateRowBottomPositions(hwnd);
            InvalidateRect(hwnd, NULL, TRUE);
        }
        return 0;
    }
    case WM_DESTROY: {
        CleanupFonts();
        PostQuitMessage(0);
        return 0;
    }
    default: return DefWindowProc(hwnd, message, wParam, lParam);
    }
    return 0;
   
}

void InitializeFonts() {
    for (int i = 0; i < FONT_COUNT; i++) {
        fonts[i].handle = CreateFont(fonts[i].cHeight, fonts[i].cWidth, fonts[i].cEscapement, fonts[i].cOrientation, fonts[i].cWeight, fonts[i].bItalic, 
            fonts[i].bUnderline, fonts[i].bStrikeOut, fonts[i].iCharSet, fonts[i].iOutPrecision,fonts[i].iClipPrecision, fonts[i].iQuality, fonts[i].iPitchAndFamily,
            fonts[i].pszFaceName);
    }
}

void InitializeTableData() {

    tableData[0][0].text = L"Высота ячейки (+12)";
    tableData[0][0].font = fonts[FONT_HEIGHT_CELL_12].handle;
    tableData[1][0].text = L"Высота символа (-12)";
    tableData[1][0].font = fonts[FONT_HEIGHT_CHAR_12].handle;
    
    tableData[2][0].text = L"FONT_TIMES";
    tableData[2][0].font = fonts[FONT_TIMES].handle;
    tableData[2][0].textColor = RGB(0, 100, 0);
    tableData[2][1].text = L"FONT_ARIAL";
    tableData[2][1].font = fonts[FONT_ARIAL].handle;
    tableData[2][1].textColor = RGB(139, 0, 139);

    tableData[0][1].text = L"Consolas";
    tableData[0][1].font = fonts[FONT_Consolas].handle;
    tableData[1][1].text = L"С засечками (ROMAN)";
    tableData[1][1].font = fonts[FONT_ROMAN].handle;
    tableData[0][2].text = L"Без засечек (Arial)";
    tableData[0][2].font = fonts[FONT_Arial].handle;
    tableData[1][2].text = L"Script";
    tableData[1][2].font = fonts[FONT_Script].handle;

    tableData[2][2].text = L"TrueType_BSUИР";
    tableData[2][2].font = fonts[FONT_ROTATE_180].handle;
    
    tableData[3][0].text = L"DEFAULT качество";
    tableData[3][0].font = fonts[FONT_SYSTEM_DEFAULT].handle;
    tableData[4][0].text = L"Низкое качество";
    tableData[4][0].font = fonts[FONT_DRAFT].handle;
    tableData[3][1].text = L"Высокое качество";
    tableData[3][1].font = fonts[FONT_PROOF].handle;
    tableData[4][1].text = L"Пиксельное качество";
    tableData[4][1].font = fonts[FONT_NONANTIALIASED].handle;
    tableData[3][2].text = L"Обычное качество (сглаживание)";
    tableData[3][2].font = fonts[FONT_ANTIALIASED].handle;
    tableData[4][2].text = L"ClearType качество (LCD)";
    tableData[4][2].font = fonts[FONT_CLEARTYPE].handle;

    for (int row = 5; row < TABLE_ROWS; row++) {
        for (int col = 0; col < TABLE_COLS; col++) {
            tableData[row][col].font = fonts[FONT_SYSTEM_DEFAULT].handle;
        }
    }
}

void CleanupFonts() {
    for (int i = 0; i < FONT_COUNT; i++) {
        if (fonts[i].handle) {
            DeleteObject(fonts[i].handle);
            fonts[i].handle = nullptr;
        }
    }
}

void UpdateRowBottomPositions(HWND hWnd) {
    HDC hdc = GetDC(hWnd);

    double currentY = 0;
    for (int row = 0; row < TABLE_ROWS; row++) {
        int rowHeight = CalculateRowHeight(hdc, tableData[row]);

        rowHeight = max(rowHeight, 30);

        currentY += rowHeight;
        rowBottomPositions[row] = currentY;
    }
    ReleaseDC(hWnd, hdc);
}

int CalculateRowHeight(HDC hdc, const Cell* cellRow) {
    int maxHeight = 0;
    int metric = 10;
    for (int col = 0; col < TABLE_COLS; col++) {
        HFONT oldFont;
        oldFont = (HFONT)SelectObject(hdc, cellRow[col].font);

        RECT textRect = { 0, 0, (int)columnWidth - metric, 0 };
        DrawText(hdc, cellRow[col].text.c_str(), -1, &textRect, DT_CALCRECT | DT_WORDBREAK | DT_EDITCONTROL);

        maxHeight = max(maxHeight, (int)textRect.bottom);

        SelectObject(hdc, oldFont);
    }
    return maxHeight + metric;
}

void RedrawTable(HDC hdc) {
    RECT clientRect = { 0, 0, windowSize.cx, windowSize.cy };
    FillRect(hdc, &clientRect, (HBRUSH)GetStockObject(WHITE_BRUSH));

    for (int row = 0; row < TABLE_ROWS; row++) {
        for (int col = 0; col < TABLE_COLS; col++) {
            bool isSelected = (row == currentCell.y && col == currentCell.x && isEditing);
            DrawCell(hdc, row, col, isSelected);
        }
    }
}

void DrawCell(HDC hdc, int row, int col, bool isSelected) {
    Cell& cell = tableData[row][col];
    RECT cellRect = GetCellRect(row, col);

    if (isSelected) {
        HBRUSH selectBrush = CreateSolidBrush(RGB(211, 211, 211)); 
        FillRect(hdc, &cellRect, selectBrush);
        DeleteObject(selectBrush);
    }

    int metric = 5;
    RECT textRect = cellRect;
    textRect.left += metric;
    textRect.top += metric;
    textRect.right -= metric;
    textRect.bottom -= metric;

    HFONT oldFont = (HFONT)SelectObject(hdc, cell.font);
    
    COLORREF oldTextColor = SetTextColor(hdc, cell.textColor);
    SetBkMode(hdc, TRANSPARENT);

    DrawText(hdc, cell.text.c_str(), -1, &textRect, DT_WORDBREAK | DT_EDITCONTROL | cell.alignment);

    SetTextColor(hdc, oldTextColor);
    SelectObject(hdc, oldFont);
    
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(0, 0 ,0)); 
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);

    if (isSelected) {
        DeleteObject(pen);
        pen = CreatePen(PS_SOLID, 3, RGB(0, 0, 0));
        SelectObject(hdc, pen);
    }

    MoveToEx(hdc, cellRect.left, cellRect.top, NULL);
    LineTo(hdc, cellRect.right, cellRect.top);
    LineTo(hdc, cellRect.right, cellRect.bottom);
    LineTo(hdc, cellRect.left, cellRect.bottom);
    LineTo(hdc, cellRect.left, cellRect.top);

    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

RECT GetCellRect(int row, int col) {
    return {
        (LONG)(col * columnWidth), // x
        (LONG)((row == 0) ? 0 : rowBottomPositions[row - 1]), // y
       
        (LONG)((col + 1) * columnWidth), // пр x
        (LONG)rowBottomPositions[row] //нижн y
    };
}

int FindColumn(int xPos) {
    int col = (int)(xPos / columnWidth);
    return max(0, min(col, TABLE_COLS - 1));
}

int FindRow(int yPos) {
    for (int row = 0; row < TABLE_ROWS; row++) {
        if (yPos < rowBottomPositions[row]) {
            return row;
        }
    }
    return TABLE_ROWS - 1;
}