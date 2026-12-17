#include <windows.h>
#include <gdiplus.h>
#include <memory>
#include <commdlg.h>

#include <string>
#include <vector>
#include <queue>
#include <mutex>
#include <condition_variable>

#include <atomic>
#include <algorithm>
#include <sstream>
#include <iomanip>

#pragma comment(lib, "Gdiplus.lib")

using namespace Gdiplus;

#define IDC_BUTTON_OPEN   1001
#define IDC_BUTTON_START  1002
const UINT WM_PROCESSING_DONE = WM_USER + 1;
struct Task
{
    int x;
    int y;
    int w;
    int h;
};

class TaskQueue
{
public:
    void push(const Task& task) 
    {
        std::lock_guard<std::mutex> lock(mutex_); 
        queue_.push(task);                        
        cv_.notify_one();                        
    } 


    bool pop(Task& out) 
    {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [&]
            {
                return stop_ || !queue_.empty();
            });

        if (stop_ && queue_.empty()) return false; 

        out = queue_.front();
        queue_.pop();
        return true;
    }

    void stop() 
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
        cv_.notify_all(); 
    }

private:
    std::mutex mutex_;
    std::condition_variable cv_;
    std::queue<Task> queue_;
    bool stop_ = false;
};

struct ThreadContext
{
    int index; 
};

HINSTANCE g_hInst = nullptr;
HWND g_hMainWnd = nullptr;
HWND g_hBtnOpen = nullptr;
HWND g_hBtnStart = nullptr;
ULONG_PTR g_gdiplusToken = 0;
std::unique_ptr<Bitmap> g_originalBmp;
std::unique_ptr<Bitmap> g_workingBmp;

std::mutex g_imageMutex; 

TaskQueue g_taskQueue;
std::vector<HANDLE> g_workerThreads;         
std::vector<ThreadContext> g_threadContexts; 
std::atomic<bool> g_workersStarted{ false };
std::atomic<int> g_tasksRemaining{ 0 };
std::atomic<bool> g_processing{ false };
LARGE_INTEGER g_qpcFrequency = { 0 };
std::unique_ptr<std::atomic<long long>[]> g_threadWorkTimeTicks;
unsigned int g_threadCount = 0; 
std::atomic<int> g_totalTasksCreated{ 0 };  
LARGE_INTEGER g_processingStartTime{ 0 };    
LARGE_INTEGER g_processingEndTime{ 0 };
const int g_imageOffsetX = 10;
const int g_imageOffsetY = 50;
std::unique_ptr<std::atomic<int>[]> g_threadTaskCount;

LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
bool ShowOpenFileDialog(std::wstring& outPath);
bool LoadImageFromFile(const std::wstring& path);
void StartWorkers();
DWORD WINAPI WorkerThreadProc(LPVOID lpParameter);
void EnqueueTasks();
void ProcessTask(const Task& task);

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow)
{
    g_hInst = hInstance;

    GdiplusStartupInput gdiplusStartupInput;
    if (GdiplusStartup(&g_gdiplusToken, &gdiplusStartupInput, nullptr) != Ok) return 0;

    if (!QueryPerformanceFrequency(&g_qpcFrequency)) g_qpcFrequency.QuadPart = 0;

    WNDCLASSEXW wcex = {};
    wcex.cbSize = sizeof(WNDCLASSEX);
    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProc;
    wcex.hInstance = hInstance;
    wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wcex.lpszClassName = L"ProgressiveImageClass";

    if (!RegisterClassExW(&wcex)) return 0;
       
    g_hMainWnd = CreateWindowW(wcex.lpszClassName, L"Лабораторная 5", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0, 1000, 700, nullptr, nullptr, hInstance, nullptr);
    if (!g_hMainWnd)return 0;
        
    ShowWindow(g_hMainWnd, nCmdShow);
    UpdateWindow(g_hMainWnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    g_taskQueue.stop(); 

    for (HANDLE hThread : g_workerThreads)
    {
        if (hThread)
        {
            WaitForSingleObject(hThread, INFINITE);
            CloseHandle(hThread);
        }
    }
    g_workerThreads.clear();

    GdiplusShutdown(g_gdiplusToken);
    return (int)msg.wParam;
}

bool ShowOpenFileDialog(std::wstring& outPath)
{
    wchar_t fileName[MAX_PATH] = L"";

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hMainWnd;
    ofn.hInstance = g_hInst;
    ofn.lpstrFilter = L"Изображения\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0Все файлы\0*.*\0";
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrDefExt = L"png";

    if (GetOpenFileNameW(&ofn))
    {
        outPath = fileName;
        return true;
    }
    return false;
}

bool LoadImageFromFile(const std::wstring& path)
{
    std::unique_ptr<Bitmap> original(new Bitmap(path.c_str()));
    if (original->GetLastStatus() != Ok) return false;
        
    const UINT w = original->GetWidth();
    const UINT h = original->GetHeight();
    if (w == 0 || h == 0) return false;
        
    std::unique_ptr<Bitmap> working(new Bitmap(w, h, PixelFormat32bppARGB));
    if (working->GetLastStatus() != Ok) return false;
        
    UINT scale = 10;
    UINT smallW = std::max<UINT>(1, w / scale);
    UINT smallH = std::max<UINT>(1, h / scale);

    std::unique_ptr<Bitmap> smallBmp(new Bitmap(smallW, smallH, PixelFormat32bppARGB));
    if (smallBmp->GetLastStatus() != Ok) return false;
        
    {
        Graphics gSmall(smallBmp.get());
        gSmall.SetInterpolationMode(InterpolationModeHighQualityBilinear);
        gSmall.DrawImage(original.get(), Rect(0, 0, smallW, smallH), 0, 0, w, h, UnitPixel);
    }

    {
        Graphics gWork(working.get());
        gWork.SetInterpolationMode(InterpolationModeHighQualityBilinear);
        gWork.DrawImage(smallBmp.get(), Rect(0, 0, w, h), 0, 0, smallW, smallH, UnitPixel);
    }
    {
        std::lock_guard<std::mutex> lock(g_imageMutex);
        g_originalBmp = std::move(original);
        g_workingBmp = std::move(working);
    }

    InvalidateRect(g_hMainWnd, nullptr, TRUE);
    return true;
}

void StartWorkers()
{
    if (g_workersStarted.exchange(true)) return; 
        
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    //unsigned int threadCount = (si.dwNumberOfProcessors > 0) ? si.dwNumberOfProcessors : 1u;
    unsigned int threadCount = 16;
    g_threadCount = threadCount;

    g_workerThreads.reserve(threadCount);
    g_threadContexts.resize(threadCount);

    g_threadWorkTimeTicks.reset(new std::atomic<long long>[threadCount]);
    for (unsigned int i = 0; i < threadCount; ++i)
    {
        g_threadWorkTimeTicks[i].store(0, std::memory_order_relaxed);
    }

    for (unsigned int i = 0; i < threadCount; ++i)
    {
        g_threadContexts[i].index = static_cast<int>(i);

        DWORD threadId = 0;
        HANDLE hThread = CreateThread(
            nullptr,                // SECURITY_ATTRIBUTES
            0,                      // размер стека по умолчанию
            WorkerThreadProc,       // функция потока
            &g_threadContexts[i],   // параметр потока
            0,                      // dwCreationFlags (0 = сразу запуск)
            &threadId               // идентификатор потока
        );

        if (hThread) g_workerThreads.push_back(hThread);
    }

    g_threadTaskCount.reset(new std::atomic<int>[threadCount]);
    for (unsigned int i = 0; i < threadCount; ++i)
    {
        g_threadTaskCount[i].store(0, std::memory_order_relaxed);
    }
}

void ProcessTask(const Task& task)
{
    {
        std::lock_guard<std::mutex> lock(g_imageMutex); //критическая секция
        if (!g_originalBmp || !g_workingBmp) return;
            
        Graphics g(g_workingBmp.get());
        g.DrawImage(g_originalBmp.get(),
            Rect(task.x, task.y, task.w, task.h), // куда в рабочем
            task.x, task.y, task.w, task.h,       // откуда в оригинале
            UnitPixel);
    }

    RECT rc;
    rc.left = g_imageOffsetX + task.x;
    rc.top = g_imageOffsetY + task.y;
    rc.right = rc.left + task.w;
    rc.bottom = rc.top + task.h;
    InvalidateRect(g_hMainWnd, &rc, FALSE);

    int left = g_tasksRemaining.fetch_sub(1) - 1; 
    if (left == 0)
    {
        if (g_qpcFrequency.QuadPart != 0) QueryPerformanceCounter(&g_processingEndTime);
        PostMessageW(g_hMainWnd, WM_PROCESSING_DONE, 0, 0);
    }
}

DWORD WINAPI WorkerThreadProc(LPVOID lpParameter)
{
    ThreadContext* ctx = static_cast<ThreadContext*>(lpParameter);
    int index = ctx ? ctx->index : 0;

    Task task;
    while (g_taskQueue.pop(task))
    {
        LARGE_INTEGER t0, t1;
        if (g_qpcFrequency.QuadPart != 0)
        {
            QueryPerformanceCounter(&t0); 
            ProcessTask(task); 
            QueryPerformanceCounter(&t1); 

            long long ticks = t1.QuadPart - t0.QuadPart;
            g_threadWorkTimeTicks[index].fetch_add(ticks, std::memory_order_relaxed);
        }
        else ProcessTask(task);
        g_threadTaskCount[index].fetch_add(1, std::memory_order_relaxed);
    }
   
    return 0; 
}

void EnqueueTasks()
{
    std::lock_guard<std::mutex> lock(g_imageMutex);
    if (!g_originalBmp || !g_workingBmp) return;
        
    const UINT w = g_originalBmp->GetWidth();
    const UINT h = g_originalBmp->GetHeight();

    const int blockSize = 64; 
    int taskCount = 0;

    for (UINT y = 0; y < h; y += blockSize)
    {
        UINT bh = std::min<UINT>(blockSize, h - y);
        for (UINT x = 0; x < w; x += blockSize)
        {
            UINT bw = std::min<UINT>(blockSize, w - x);
            Task t;
            t.x = static_cast<int>(x);
            t.y = static_cast<int>(y);
            t.w = static_cast<int>(bw);
            t.h = static_cast<int>(bh);
            g_taskQueue.push(t);
            ++taskCount;
        }
    }

    g_tasksRemaining = taskCount; 
    g_totalTasksCreated = taskCount;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_CREATE:
    {
        g_hBtnOpen = CreateWindowW( L"BUTTON", L"Открыть изображение...", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 10, 10, 180, 30, hWnd, (HMENU)IDC_BUTTON_OPEN, g_hInst, nullptr);
        g_hBtnStart = CreateWindowW(L"BUTTON", L"Начать обработку", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 200, 10, 160, 30, hWnd, (HMENU)IDC_BUTTON_START, g_hInst, nullptr);
        EnableWindow(g_hBtnStart, FALSE);
    }
    break;

    case WM_COMMAND:
    {
        int id = LOWORD(wParam);
        if (id == IDC_BUTTON_OPEN)
        {
            if (g_processing.load()) break; 
               
            std::wstring path;
            if (ShowOpenFileDialog(path))
            {
                if (LoadImageFromFile(path)) EnableWindow(g_hBtnStart, TRUE);
                else MessageBoxW(hWnd, L"Не удалось загрузить изображение.", L"Ошибка", MB_ICONERROR);
            }
        }
        else if (id == IDC_BUTTON_START)
        {
            if (!g_originalBmp || !g_workingBmp) break;
            if (g_processing.exchange(true)) break;

            EnableWindow(g_hBtnOpen, FALSE);
            EnableWindow(g_hBtnStart, FALSE);

            StartWorkers();

            if (g_threadWorkTimeTicks)
            {
                for (unsigned int i = 0; i < g_threadCount; ++i)
                {
                    g_threadWorkTimeTicks[i].store(0, std::memory_order_relaxed);
                }
            }
            if (g_qpcFrequency.QuadPart != 0)
            {
                QueryPerformanceCounter(&g_processingStartTime);
            }
            EnqueueTasks();
        }
    }
    break;

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        {
            std::lock_guard<std::mutex> lock(g_imageMutex);
            if (g_workingBmp)
            {
                Graphics g(hdc);
                g.DrawImage(g_workingBmp.get(), g_imageOffsetX, g_imageOffsetY);
            }
            else
            {
                const wchar_t* text = L"Нажмите \"Открыть изображение...\"";
                TextOutW(hdc, 10, 60, text, (int)wcslen(text));
            }
        }
        EndPaint(hWnd, &ps);
    }
    break;

    case WM_PROCESSING_DONE:
    {
        g_processing = false;
        EnableWindow(g_hBtnOpen, TRUE);
        EnableWindow(g_hBtnStart, TRUE);
        InvalidateRect(hWnd, nullptr, FALSE);
        std::wostringstream oss;
       
        double totalProcessingTimeMs = 0.0;
        if (g_qpcFrequency.QuadPart != 0 && g_processingStartTime.QuadPart != 0 && g_processingEndTime.QuadPart != 0)
        {
            long long totalTicks = g_processingEndTime.QuadPart - g_processingStartTime.QuadPart;
            totalProcessingTimeMs = totalTicks * 1000.0 / static_cast<double>(g_qpcFrequency.QuadPart);
        }

        oss << L"Всего задач создано: " << g_totalTasksCreated.load() << L"\n";
        oss << L"Общее время обработки: " << totalProcessingTimeMs << L" мс\n\n";
        oss << L"Всего потоков: " << g_workerThreads.size() << L"\r\n\r\n";
        oss << std::fixed << std::setprecision(3);

        if (g_threadWorkTimeTicks && g_qpcFrequency.QuadPart != 0)
        {
            for (unsigned int i = 0; i < g_threadCount; ++i)
            {
                long long ticks = g_threadWorkTimeTicks[i].load(std::memory_order_relaxed);
                double ms = ticks * 1000.0 / static_cast<double>(g_qpcFrequency.QuadPart);
                int taskCount = g_threadTaskCount[i].load(std::memory_order_relaxed);
                oss << L"Поток #" << i << L": " << ms << L" мс, задач: " << taskCount << L"\n";
            }
        }

        std::wstring msg = oss.str();
        MessageBoxW(hWnd, msg.c_str(), L"Статистика потоков", MB_OK);
    }
    break;

    case WM_DESTROY:
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProcW(hWnd, message, wParam, lParam);
    }
    return 0;
}