#define UNICODE
#define _UNICODE
#include <windows.h>
#include <chrono>
#include <cstdio>

class Stopwatch {
public:
    using Clock = std::chrono::steady_clock;

    //Start the stopwatch
    void start() {
        if(!running) {
            start_time = Clock::now();
            running = true;
        }
    }

    //Stop the stopwatch
    void stop() {
        if(running) {
            accumulated += std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start_time);
            running = false;
        }
    }

    //Reset the stopwatch
    void reset() {
        running = false;
        accumulated = std::chrono::milliseconds{0};
    }

    //Is the stopwatch running?
    bool is_running() const {
        return running;
    }

    //Get the elapsed time in milliseconds
    long long elapsed_ms() const {
        auto total = accumulated;
        if(running) {
            total += std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start_time);
        }
        return total.count();
    }

private:
    bool running = false;
    Clock::time_point start_time{};
    std::chrono::milliseconds accumulated{0};
};

struct CircleButton {
    int cx = 0;
    int cy = 0;
    int radius = 38;

    bool contains(int x, int y) const{
        long long dx = static_cast<long long>(x-cx);
        long long dy = static_cast<long long>(y-cy);
        //dx^2 + dy^2 <= r^2
        return(dx*dx + dy*dy) <= static_cast<long long>(radius)*radius;  
    }
};

namespace {
    constexpr UINT_PTR TIMER_ID_TICK = 1;

    Stopwatch stopwatch;
    CircleButton resetBtn;
    CircleButton toggleBtn;

    void update_layout(int width, int height) {
        int buttonY = static_cast<int>(height * 0.72);
        int ofsetX = 78;

        resetBtn.cx = width/2 - ofsetX;
        resetBtn.cy = buttonY;

        toggleBtn.cx = width/2 + ofsetX;
        toggleBtn.cy = buttonY;
    }

    void draw_button(HDC hdc, const CircleButton& btn, COLORREF textColor, COLORREF fillColor, const wchar_t* label, HFONT font) {
        // Draw the button circle
        HBRUSH brush = CreateSolidBrush(fillColor);
        HPEN pen = CreatePen(PS_SOLID, 1, fillColor); // White border

        HGDIOBJ oldBrush = SelectObject(hdc, brush);
        HGDIOBJ oldPen = SelectObject(hdc, pen);

        Ellipse(hdc, btn.cx - btn.radius, btn.cy - btn.radius, btn.cx + btn.radius, btn.cy + btn.radius);
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(brush);
        DeleteObject(pen);

        HGDIOBJ oldFont = SelectObject(hdc, font);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, textColor);

        RECT textRect = { btn.cx - btn.radius, btn.cy - btn.radius, btn.cx + btn.radius, btn.cy + btn.radius };

        DrawTextW(hdc, label, -1, &textRect, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
        SelectObject(hdc, oldFont);
        SelectObject(hdc, oldPen);
        SelectObject(hdc, oldBrush);

        DeleteObject(pen);
        DeleteObject(brush);
    }
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CREATE:{
            RECT rc{};
            GetClientRect(hwnd, &rc);
            update_layout(rc.right - rc.left, rc.bottom - rc.top);
            SetTimer(hwnd, TIMER_ID_TICK, 16, NULL); // 16ms timer for title update
            return 0;
        }

        case WM_SIZE: {
            int width = LOWORD(lParam);
            int height = HIWORD(lParam);
            update_layout(width, height);
            InvalidateRect(hwnd, NULL, FALSE); // Trigger a repaint
            return 0;
        }
        
        case WM_LBUTTONDOWN: {
            //use GET_X_LPARAM and GET_Y_LPARAM to extract the x and y coordinates from lParam
            int x = static_cast<int>(LOWORD(lParam));
            int y = static_cast<int>(HIWORD(lParam));

            if(toggleBtn.contains(x, y)) {
                if(stopwatch.is_running()) {
                    stopwatch.stop();
                } else {
                    stopwatch.start();
                }
                InvalidateRect(hwnd, NULL, FALSE); // Trigger a repaint
            } else if(resetBtn.contains(x, y)) {
                stopwatch.reset();
                InvalidateRect(hwnd, NULL, FALSE); // Trigger a repaint
            }

            return 0;
        }

        case WM_TIMER:{
            if(wParam == TIMER_ID_TICK && stopwatch.is_running()) {
                // Trigger a repaint to update the display
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_ERASEBKGND: {
            // Prevent flickering by not erasing the background
            return 1; // Non-zero return value indicates that the background has been erased
        }


        case WM_PAINT: {    
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);

            RECT clientRect{};
            GetClientRect(hwnd, &clientRect);
            int width = clientRect.right - clientRect.left;
            int height = clientRect.bottom - clientRect.top;

            //creating buffered in memory to reduce flickering
            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBitmap = CreateCompatibleBitmap(hdc, width, height);
            HGDIOBJ oldBitmap = SelectObject(memDC, memBitmap);

            //bg color
            HBRUSH bgBrush = CreateSolidBrush(RGB(0, 0, 0));
            FillRect(memDC, &clientRect, bgBrush);
            DeleteObject(bgBrush);

            //convert elapsed time to seconds and milliseconds
            long long elapsed = stopwatch.elapsed_ms();
            int centis = static_cast<int>((elapsed / 10) % 100); // centiseconds
            int seconds = static_cast<int>((elapsed / 1000) % 60); // seconds
            int minutes = static_cast<int>(elapsed / 60000); // minutes

            wchar_t timeText[32]{};
            swprintf(timeText, 32, L"%02d:%02d.%02d", minutes, seconds, centis);

            //Create a font for the text
            HFONT hFont = CreateFontW(
                64, 0, 0, 0, FW_LIGHT, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas"
            );
            HGDIOBJ oldFont = SelectObject(memDC, hFont);
            SetBkMode(memDC, TRANSPARENT);
            SetTextColor(memDC, RGB(255, 255, 255)); // white text color

            RECT text_rc = {0, 80, width, 200};
            DrawTextW(memDC, timeText, -1, &text_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            // Clean up
            SelectObject(memDC, oldFont);
            DeleteObject(hFont);

            //buttons Reset and Start / Stop
            HFONT btnFont = CreateFontW(
                16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
            );

            draw_button(
                memDC, resetBtn,
                RGB(44, 44, 46), RGB(235, 235, 245),
                L"Reset", btnFont
            );

            bool isRunning = stopwatch.is_running();
            if (stopwatch.is_running()) {
                draw_button(
                    memDC, toggleBtn,
                    RGB(58, 18, 18), RGB(255, 69, 58),
                    L"Stop", btnFont
                );
            } else {
                draw_button(
                    memDC, toggleBtn,
                    RGB(16, 54, 28), RGB(48, 209, 88),
                    L"Start", btnFont
                );
            }

            // Clean up
            DeleteObject(btnFont);

            BitBlt(hdc, 0, 0, width, height, memDC, 0, 0, SRCCOPY);

            // Clean up memory DC and bitmap
            SelectObject(memDC, oldBitmap);
            DeleteObject(memBitmap);
            DeleteDC(memDC);

            EndPaint(hwnd, &ps);
            return 0;

        }

        case WM_DESTROY:
            //telling the message loop to stop
            KillTimer(hwnd, TIMER_ID_TICK);
            PostQuitMessage(0);
            return 0;

        default:
            //telling the message loop to handle the message
            return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow) {
    // Register the window class
    WNDCLASS wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"Clock";
    wc.hCursor=LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);


    // Create the window
    HWND hwnd = CreateWindowEx(
        0,                                    // Optional window styles.
        wc.lpszClassName,                     // Window class
        L"Clock",                             // Window text
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,// Window style
        100, 100, 380, 500,                   // Size and position

        NULL,       // Parent window    
        NULL,       // Menu
        hInstance,  // Instance handle
        NULL        // Additional application data
    );

    if (hwnd == NULL) {
        return 0;
    }

    ShowWindow(hwnd, nCmdShow);

    // Run the message loop
    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return 0;
}

//g++ main.cpp -o clock.exe -lgdi32 -mwindows -municode ; if ($?) { .\clock.exe }