#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include "desktop.h"
namespace latenightfm {
#ifdef LATENIGHTFM_VST3
static const wchar_t *title = L"HdslaveLateNightFMVST3";
#else
static const wchar_t *title = L"HdslaveLateNightFMCLAP";
#endif
static LRESULT CALLBACK procedure(HWND win, UINT msg, WPARAM w, LPARAM l) {
    Desktop *d = reinterpret_cast<Desktop *>(GetWindowLongPtrW(win, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        d = static_cast<Desktop *>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams);
        SetWindowLongPtrW(win, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(d));
    }
    if (d)
        switch (msg) {
        case WM_NCDESTROY:
            d->native = nullptr;
            SetWindowLongPtrW(win, GWLP_USERDATA, 0);
            break;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc = BeginPaint(win, &ps);
            BITMAPINFO b{};
            b.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            b.bmiHeader.biWidth = d->w;
            b.bmiHeader.biHeight = -d->h;
            b.bmiHeader.biPlanes = 1;
            b.bmiHeader.biBitCount = 32;
            b.bmiHeader.biCompression = BI_RGB;
            SetDIBitsToDevice(dc, 0, 0, d->w, d->h, 0, 0, 0, d->h, d->pixels, &b, DIB_RGB_COLORS);
            EndPaint(win, &ps);
            return 0;
        }
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_MOUSEMOVE:
            if (msg == WM_MOUSEMOVE && GetCapture() != win)
                return 0;
            if (msg == WM_LBUTTONDOWN)
                SetCapture(win);
            d->pointer(msg == WM_LBUTTONDOWN ? 0 : msg == WM_MOUSEMOVE ? 1 : 2, GET_X_LPARAM(l), GET_Y_LPARAM(l));
            if (msg == WM_LBUTTONUP)
                ReleaseCapture();
            [[fallthrough]];
        case WM_TIMER:
            if (d->paintNow())
                InvalidateRect(win, nullptr, FALSE);
            return 0;
        case WM_CAPTURECHANGED:
            d->pointer(2, 0, 0);
            return 0;
        }
    return DefWindowProcW(win, msg, w, l);
}
static HMODULE module() {
    HMODULE m = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&procedure), &m);
    return m;
}
bool Desktop::attach(void *parent) {
    if (!parent || native)
        return false;
    WNDCLASSW wc{};
    wc.hInstance = module();
    wc.lpfnWndProc = procedure;
    wc.lpszClassName = title;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return false;
    native = CreateWindowExW(0, title, L"", WS_CHILD, 0, 0, w, h, (HWND)parent, nullptr, wc.hInstance, this);
    return native != nullptr;
}
void Desktop::remove() {
    if (native)
        DestroyWindow((HWND)native);
    UnregisterClassW(title, module());
}
bool Desktop::show(bool on) {
    if (!native)
        return false;
    if (on)
        SetTimer((HWND)native, 1, 33, nullptr);
    else
        KillTimer((HWND)native, 1);
    ShowWindow((HWND)native, on ? SW_SHOWNA : SW_HIDE);
    return true;
}
} // namespace latenightfm
