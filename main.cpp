#define UNICODE
#define _UNICODE
#include <windows.h>
#include <chrono>
#include <cstdio>
#include <vector>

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
    int radius = 42;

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
    std::vector<long long> laps;

    void format_time(long long elapsed_ms, wchar_t* buffer, size_t buffer_size) {
        int centis = static_cast<int>((elapsed_ms / 10) % 100); // centiseconds
        int seconds = static_cast<int>((elapsed_ms / 1000) % 60); // seconds
        int minutes = static_cast<int>(elapsed_ms / 60000); // minutes
        swprintf(buffer, buffer_size, L"%02d:%02d.%02d", minutes, seconds, centis);
    }

    void record_lap() {
        if(stopwatch.is_running()) {
            laps.push_back(stopwatch.elapsed_ms());
        }
    }

    void toggle_start_stop(){
        if(stopwatch.is_running()) {
            stopwatch.stop();
        } else {
            stopwatch.start();
        }
    }

    void reset_all() {
        if(!stopwatch.is_running()) {
            stopwatch.reset();
            laps.clear();
        }
    }

    void update_layout(int width, int height) {
        int buttonY = static_cast<int>(height * 0.48);
        int ofsetX = 86;

        resetBtn.cx = width/2 - ofsetX;
        resetBtn.cy = buttonY;

        toggleBtn.cx = width/2 + ofsetX;
        toggleBtn.cy = buttonY;
    }

    void draw_button(HDC hdc, const CircleButton& btn, COLORREF textColor, COLORREF fillColor, const wchar_t* label, HFONT font) {
        // Draw the button circle with a subtle iOS-style ring
        COLORREF ringColor = RGB(58, 58, 62);
        HBRUSH brush = CreateSolidBrush(fillColor);
        HPEN pen = CreatePen(PS_SOLID, 1, ringColor); // White border

        HGDIOBJ oldBrush = SelectObject(hdc, brush);
        HGDIOBJ oldPen = SelectObject(hdc, pen);

        Ellipse(hdc, btn.cx - btn.radius, btn.cy - btn.radius, btn.cx + btn.radius, btn.cy + btn.radius);
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(brush);
        DeleteObject(pen);

        HGDIOBJ oldFont = SelectObject(hdc, font);
        SetTextColor(hdc, textColor);

        RECT textRect = { btn.cx - btn.radius, btn.cy - btn.radius, btn.cx + btn.radius, btn.cy + btn.radius };

        DrawTextW(hdc, label, -1, &textRect, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
        SelectObject(hdc, oldFont);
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
            int x = static_cast<short>(LOWORD(lParam));
            int y = static_cast<short>(HIWORD(lParam));

            if(toggleBtn.contains(x, y)) {
                toggle_start_stop();
                InvalidateRect(hwnd, NULL, FALSE); // Trigger a repaint
            } else if(resetBtn.contains(x, y)) {
                if(stopwatch.is_running()) {
                    record_lap();
                } else {
                    reset_all();
                }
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

        case WM_KEYDOWN: {
            //ignore auto-repeat key presses
            if((lParam & (1<<30)) != 0) {
                return 0;
            }

            if(wParam == VK_SPACE) {
                toggle_start_stop();
                InvalidateRect(hwnd, NULL, FALSE); // Trigger a repaint
            } else if(wParam == 'L') {
                record_lap();
                InvalidateRect(hwnd, NULL, FALSE); // Trigger a repaint
            } else if(wParam == 'R') {
                reset_all();
                InvalidateRect(hwnd, NULL, FALSE); // Trigger a repaint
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
            wchar_t timeText[32]{};
            format_time(elapsed, timeText, 32);

            //Create a font for the text
            HFONT hFont = CreateFontW(
                62, 0, 0, 0, FW_LIGHT, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas"
            );
            HGDIOBJ oldFont = SelectObject(memDC, hFont);
            SetBkMode(memDC, TRANSPARENT);
            SetTextColor(memDC, RGB(248, 248, 250)); // white text color

            int timerBottom = resetBtn.cy - resetBtn.radius - 28;
            int timerTop = (timerBottom > 140) ? (timerBottom - 96) : 44;
            RECT text_rc = {0, timerTop, width, timerBottom};
            DrawTextW(memDC, timeText, -1, &text_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            // Clean up
            SelectObject(memDC, oldFont);
            DeleteObject(hFont);

            //buttons Reset and Start / Stop
            HFONT btnFont = CreateFontW(
                18, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
            );

            bool isRunning = stopwatch.is_running();

            draw_button(
                memDC, resetBtn,
                RGB(224, 224, 228), // textColor
                RGB(34, 34, 38),    // fillColor
                isRunning ? L"Lap" : L"Reset", btnFont
            );

            if (isRunning) {
                draw_button(
                    memDC, toggleBtn,
                    RGB(255, 69, 58), RGB(58, 18, 20),
                    L"Stop", btnFont
                );
            } else {
                draw_button(
                    memDC, toggleBtn,
                    RGB(48, 209, 88), RGB(12, 46, 26),
                    L"Start", btnFont
                );
            }

            // Clean up
            DeleteObject(btnFont);

            // 4. Laps list below buttons (newest first)
            if (!laps.empty()) {
                int dividerY = resetBtn.cy + resetBtn.radius + 22;
                if (dividerY < height - 24) {
                    HPEN divPen = CreatePen(PS_SOLID, 1, RGB(38, 38, 42));
                    HGDIOBJ oldDivPen = SelectObject(memDC, divPen);
                    MoveToEx(memDC, 28, dividerY, nullptr);
                    LineTo(memDC, width - 28, dividerY);
                    SelectObject(memDC, oldDivPen);
                    DeleteObject(divPen);
                }

                HFONT lapFont = CreateFontW(
                    19, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                    CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas"
                );

                HGDIOBJ prevLapFont = SelectObject(memDC, lapFont);

                int listTop = dividerY + 10;
                int rowHeight = 28;
                int maxVisible = (height - listTop - 12) / rowHeight;

                int totalLaps = static_cast<int>(laps.size());
                int shown = 0;
                int colLeft = 32;
                int colRight = width - 32;

                for (int i = totalLaps - 1; i >= 0 && shown < maxVisible; --i, ++shown) {
                    bool isNewest = (i == totalLaps - 1);
                    SetTextColor(memDC, isNewest ? RGB(248, 248, 250) : RGB(152, 152, 160));

                    wchar_t lapLabel[24]{};
                    wchar_t formatted[32]{};
                    swprintf(lapLabel, 24, L"Lap %02d", i + 1);
                    format_time(laps[i], formatted, 32);

                    int rowY = listTop + shown * rowHeight;
                    RECT leftRect{colLeft, rowY, colRight, rowY + rowHeight};
                    RECT rightRect{colLeft, rowY, colRight, rowY + rowHeight};

                    DrawTextW(memDC, lapLabel, -1, &leftRect, DT_SINGLELINE | DT_LEFT | DT_VCENTER);
                    DrawTextW(memDC, formatted, -1, &rightRect, DT_SINGLELINE | DT_RIGHT | DT_VCENTER);
                }

                SelectObject(memDC, prevLapFont);
                DeleteObject(lapFont);
            }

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