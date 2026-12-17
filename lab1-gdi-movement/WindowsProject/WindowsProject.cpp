#include <windows.h>

struct Matrix {
	int m[3][3];
};
struct Point {
	int x, y;
};

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
void DrawRectangle(HWND);
void MoveRectKey(WPARAM, HWND);
void MoveRectMouse(WPARAM, HWND);
bool CheckBorders(HWND hWnd, const Point rectAngles[4]);
int speed = 15;
bool ctrl;
Matrix A;
Point P;

Point rectAngles[4] = {
	{100, 50},   // лв
	{150, 50},   // пв
	{150, 100},  // пн
	{100, 100}   // лн
};

Matrix transl(int tx, int ty) {
	Matrix T;
	T.m[0][0] = 1; T.m[0][1] = 0; T.m[0][2] = tx;
	T.m[1][0] = 0; T.m[1][1] = 1; T.m[1][2] = ty;
	T.m[2][0] = 0; T.m[2][1] = 0; T.m[2][2] = 1;
	return T;
}

Point Affine(const Point* p, const Matrix* matrix) {
	Point result;
	result.x = matrix->m[0][0] * p->x + matrix->m[0][1] * p->y + matrix->m[0][2] * 1;
	result.y = matrix->m[1][0] * p->x + matrix->m[1][1] * p->y + matrix->m[1][2] * 1;
	return result;
}

void TransRect(Point corners[4], const Matrix* matrix) {
	for (int i = 0; i < 4; i++) {
		corners[i] = Affine(&corners[i], matrix);
	}
}

ACCEL accelerator_table[] = {
	{ FCONTROL | FALT | FVIRTKEY, 'Z'} 
};

int APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) { 
	
	WNDCLASSEX wcex = {}; HWND hWnd; MSG msg; 

	wcex.cbSize = sizeof(WNDCLASSEX);
	//wcex.style = CS_DBLCLKS; // обработка двойных кликов
	wcex.lpfnWndProc = WndProc;
	//wcex.cbClsExtra = 0;
	//wcex.cbWndExtra = 0;
	wcex.hInstance = hInstance;
	//wcex.hIcon = LoadIcon(NULL, IDI_APPLICATION);
	//wcex.hCursor = LoadCursor(NULL, IDC_ARROW);
	wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	//wcex.lpszMenuName = NULL;
	wcex.lpszClassName = L"MoveRectangle"; 
	wcex.hIconSm = wcex.hIcon;

	RegisterClassEx(&wcex);

	hWnd = CreateWindow(L"MoveRectangle", L"MoveRectangle",
		WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0,
		CW_USEDEFAULT, 0, NULL, NULL, hInstance, NULL);

	ShowWindow(hWnd, nCmdShow);
	UpdateWindow(hWnd);

	HACCEL hAccelerator_table = CreateAcceleratorTable(accelerator_table, ARRAYSIZE(accelerator_table));
	while (GetMessage(&msg, NULL, 0, 0)) {
	if (!TranslateAccelerator(hWnd, hAccelerator_table, &msg)) {
		//TranslateMessage(&msg); будет работать потому что обрабатываю wm_char сама - без отработки wm_char
		DispatchMessage(&msg);
	}
}
	//DestroyAcceleratorTable(hAccelerator_table); 

	return (int)msg.wParam;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
	switch (message) {
	case WM_DESTROY:
		PostQuitMessage(0);
		break;
	case WM_PAINT:
		DrawRectangle(hWnd);
		break;
	case WM_KEYDOWN: 
		MoveRectKey(wParam, hWnd);
		break;
	case WM_MOUSEWHEEL:
		MoveRectMouse(wParam, hWnd);
		break;
	case WM_COMMAND:
			PostMessage(hWnd, WM_CLOSE, 0, 0);
			return 0;
		break;
	case WM_CLOSE: {
			int result = MessageBox(
				hWnd,                               
				L"Уверены, что хотите выйти?",    
				L"Подтверждение выхода",             
				MB_YESNO | MB_ICONQUESTION          
			);
			if (result == IDYES) DestroyWindow(hWnd);
		}
		return 0; 
	default:
		return DefWindowProc(hWnd, message, wParam, lParam);
	}
	return 0;
}

void DrawRectangle(HWND hwnd) {

	HDC hdc; 
	PAINTSTRUCT ps; 
	hdc = BeginPaint(hwnd, &ps); 
	HBRUSH hBrush = CreateSolidBrush(RGB(255, 0, 0));
	HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, hBrush); 
	Rectangle(hdc, rectAngles[0].x, rectAngles[0].y, rectAngles[2].x, rectAngles[2].y);
	SelectObject(hdc, oldBrush); 
	DeleteObject(hBrush); 
	EndPaint(hwnd, &ps); 
}

void MoveRectKey(WPARAM key, HWND hWnd) { //WPARAM - виртуальный код клавиши 
	int tx = 0, ty = 0;
	switch (key) {
	case 'I':
		ty = -speed;
		break;
	case 'K': 
		ty = speed;
		break;
	case 'L': 
		tx = speed;
		break;
	case 'J': 
		tx = -speed;
		break;
	default:
		return;
	}
	Point newRectAngles[4];
	for (int i = 0; i < 4; i++) {
		newRectAngles[i] = rectAngles[i];
	}
	Matrix t = transl(tx, ty);
	TransRect(newRectAngles, &t);
	if (CheckBorders(hWnd, newRectAngles)) {
		for (int i = 0; i < 4; i++) {
			rectAngles[i] = newRectAngles[i];
		}
		InvalidateRect(hWnd, NULL, TRUE);
	}
}

void MoveRectMouse(WPARAM wParam, HWND hWnd) {
	int delta = GET_WHEEL_DELTA_WPARAM(wParam); // вн + вв -

	ctrl = GetKeyState(VK_CONTROL) & 0x8000;

	int s = (delta < 0) ? +1 : -1; 
	int tx = s * speed;
	int ty = s * speed;

	if (!ctrl) tx = -tx;

	Point newRectAngles[4];
	for (int i = 0; i < 4; i++) {
		newRectAngles[i] = rectAngles[i];
	}
	Matrix t = transl(tx, ty);
	TransRect(newRectAngles, &t);
	if (CheckBorders(hWnd, newRectAngles)) {
		for (int i = 0; i < 4; i++) {
			rectAngles[i] = newRectAngles[i];
		}
		InvalidateRect(hWnd, NULL, TRUE);
	}
}

bool CheckBorders(HWND hWnd, const Point rectAngles[4]) {
	RECT rc;
	GetClientRect(hWnd, &rc);
	int clientW = rc.right - rc.left;
	int clientH = rc.bottom - rc.top;

	for (int i = 0; i < 4; i++) {
		if (rectAngles[i].x < 0 || rectAngles[i].x > clientW ||
			rectAngles[i].y < 0 || rectAngles[i].y > clientH) {
			return false;
		}
	}
	return true;
}


