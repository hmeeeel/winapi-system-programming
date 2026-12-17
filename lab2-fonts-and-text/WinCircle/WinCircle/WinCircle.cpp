#include <windows.h>
#include <string>

const double M_PI = 3.14;

LRESULT CALLBACK WindowProc(HWND, UINT, WPARAM, LPARAM);
void UpdateTextWithInput(const TCHAR c, const size_t count);
void DrawTextInCircle(const HDC hdc);
void FillBackground(const HDC hdc);
SIZE CalculateCharSize(const HDC hdc, const std::wstring& str);

const int WINDOW_WIDTH = 1000;
const int WINDOW_HEIGHT = 600;
const int MIN_LETTER_DISTANCE = 30;
int radius = 150;

std::wstring text;
SIZE windowSize = { WINDOW_WIDTH, WINDOW_HEIGHT };

//LOGFONT lf = { 0, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"a_CampusPrspDnSh"};
LOGFONT lf = { 0, 0, 0, 0, 0, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Arial" };
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"Lab2";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassEx(&wc);

    CreateWindowEx(
        0, L"Lab2", L"Текст по окружности",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT,
        WINDOW_WIDTH, WINDOW_HEIGHT, nullptr, nullptr, hInstance, nullptr
    );

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return static_cast<int>(msg.wParam);
}

LRESULT CALLBACK WindowProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        DrawTextInCircle(hdc);
        EndPaint(hWnd, &ps);
        break;
    }

    case WM_CHAR: {
        TCHAR c = static_cast<TCHAR>(wParam);
        int count = LOWORD(lParam);
        UpdateTextWithInput(c, count);
        InvalidateRect(hWnd, nullptr, TRUE);
        break;
    }

    case WM_SIZE: {
        windowSize.cx = LOWORD(lParam);
        windowSize.cy = HIWORD(lParam);
        InvalidateRect(hWnd, nullptr, FALSE);
        break;
    }
    case WM_MOUSEWHEEL: {
        int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        if (delta > 0) {
            radius += 10;
        }
        else {
            radius -= 10;
        }

        if (radius < 5) {
            radius = 5;
        }
        if (radius > 420) {
            radius = 420;
        }

        InvalidateRect(hWnd, NULL, TRUE);
        break;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hWnd, msg, wParam, lParam);
    }

    return 0;
}

void UpdateTextWithInput(const TCHAR c, const size_t count) {
    if (c != VK_BACK) {
        text.append(count, c);
    }
    else if (!text.empty()) {
        int lengthToRemove = min(count, text.length());
        text.erase(text.length() - lengthToRemove, lengthToRemove);
    }
}

void DrawTextInCircle(const HDC hdc) {
    FillBackground(hdc);
    int length = (int)text.length();
    if (length == 0) return;

    SetGraphicsMode(hdc, GM_ADVANCED);
    HFONT hFont = CreateFontIndirect(&lf);
    HFONT hOldFont = (HFONT)SelectObject(hdc, hFont);
    
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(0, 0, 0));

    SIZE sampleCharSize = CalculateCharSize(hdc, L"W"); // средняя буква
    double avgCharWidth = sampleCharSize.cx;
   
    double arcStep = avgCharWidth + MIN_LETTER_DISTANCE;
   
    double perimeter = arcStep * length;
   // double radius = perimeter / (2.0 * M_PI);
    //int radius = 150;
    double angleStep = 2.0 * M_PI / length;
    
    int centerX = windowSize.cx / 2;
    int centerY = windowSize.cy / 2;

    for (size_t i = 0; i < length; i++) {

        //  -π/2 - нач сверху
        const double angle = i * angleStep - M_PI / 2.0 + 0.001;
        
        // з. передвижения
        double posX = centerX + radius * cos(angle);
        double posY = centerY + radius * sin(angle);
 
        double rotationAngle = angle + M_PI / 2.0;
        
        std::wstring singleChar(1, text[i]);
        SIZE charSize = CalculateCharSize(hdc, singleChar);

        XFORM oldTransform;
        GetWorldTransform(hdc, &oldTransform);
        
        XFORM xForm;
        xForm.eM11 = (FLOAT)cos(rotationAngle);
        xForm.eM12 = (FLOAT)sin(rotationAngle);
        xForm.eM21 = (FLOAT)-sin(rotationAngle);
        xForm.eM22 = (FLOAT)cos(rotationAngle);
        xForm.eDx = (FLOAT)posX;
        xForm.eDy = (FLOAT)posY;
        
        SetWorldTransform(hdc, &xForm);
        

        RECT rect = {
            -charSize.cx / 2,
            -charSize.cy / 2,
            charSize.cx / 2,
            charSize.cy / 2
        };
        
       //  DrawText(hdc, singleChar.c_str(), 1, &rect, DT_NOCLIP | TA_BASELINE);

        SetTextAlign(hdc, DT_NOCLIP | TA_BASELINE);
        ExtTextOutW(hdc, 0, 0, 0, nullptr, singleChar.c_str(), 1, nullptr);



        SetWorldTransform(hdc, &oldTransform);
    }

    SelectObject(hdc, hOldFont);
    DeleteObject(hFont);
    
    SetGraphicsMode(hdc, GM_COMPATIBLE);
}

void FillBackground(const HDC hdc) {
    RECT rect = { 0, 0, windowSize.cx, windowSize.cy };
    FillRect(hdc, &rect, (HBRUSH)(COLOR_WINDOW + 1));
}

SIZE CalculateCharSize(const HDC hdc, const std::wstring& str) {
    RECT textRect = { 0, 0, 0, 0 };
    DrawText(hdc, str.c_str(), -1, &textRect, DT_CALCRECT);
    return {
        textRect.right - textRect.left,
        textRect.bottom - textRect.top
    };
}