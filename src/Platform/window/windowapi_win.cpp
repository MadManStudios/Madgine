#include "../platformlib.h"

#if WINDOWS

#    include "../input/inputevents.h"
#    include "../input/rawinput_win.h"
#    include "windowapi.h"
#    include "windowsettings.h"

#    define NOMINMAX
#    include <Windows.h>
#    include <windowsx.h>

#    if WINAPI_FAMILY_PARTITION(WINAPI_PARTITION_DESKTOP)

namespace Engine {
namespace Platform {
    namespace Window {

        // Draw at the screen's resolution: a process that is not DPI-aware is rendered at 96 dpi and its frame stretched
        // by Windows (blurred on a 150 % display). Per-monitor aware, the widgets scale their logical sizes by the
        // system's factor instead (applyGeometry). MADGINE_DPI_AWARE=0 keeps the stretched 96 dpi window.
        static float initScalingFactor()
        {
            if (const char *env = std::getenv("MADGINE_DPI_AWARE"); env && env[0] == '0')
                return 1.0f;
            HMODULE user32 = GetModuleHandleA("user32.dll");
            if (!user32)
                return 1.0f;
            using SetContext = BOOL(WINAPI *)(HANDLE);
            using GetDpi = UINT(WINAPI *)();
            auto setContext = reinterpret_cast<SetContext>(reinterpret_cast<void *>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
            auto getDpi = reinterpret_cast<GetDpi>(reinterpret_cast<void *>(GetProcAddress(user32, "GetDpiForSystem")));
            if (!setContext || !getDpi)
                return 1.0f;
            setContext(reinterpret_cast<HANDLE>(static_cast<intptr_t>(-4))); // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
            if (!IsProcessDPIAware())
                return 1.0f;
            return static_cast<float>(getDpi()) / 96.0f;
        }

        DLL_EXPORT const PlatformCapabilities platformCapabilities {
            true,
            initScalingFactor()
        };

        struct WindowsWindow;

        extern std::unordered_map<HWND, WindowsWindow> sWindows;

        struct WindowsWindow final : OSWindow {
            WindowsWindow(HWND hwnd)
                : OSWindow((uintptr_t)hwnd)
                , mKeyDown {}
            {
            }

            bool handle(UINT msg, WPARAM wParam, LPARAM lParam)
            {
                bool handled = true;

                if (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) {
                    PlatformVector windowPos = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                    PlatformVector screenPos = windowPos + renderPos();
                    switch (msg) {
                    case WM_LBUTTONDOWN:
                        captureInput();
                        onEvent(Input::PointerPressEvent { windowPos, screenPos, Input::MouseButton::LEFT_BUTTON, controlKeyState() });
                        break;
                    case WM_LBUTTONUP:
                        releaseInput();
                        onEvent(Input::PointerReleaseEvent { windowPos, screenPos, Input::MouseButton::LEFT_BUTTON, controlKeyState() });
                        break;
                    case WM_RBUTTONDOWN:
                        captureInput();
                        onEvent(Input::PointerPressEvent { windowPos, screenPos, Input::MouseButton::RIGHT_BUTTON, controlKeyState() });
                        break;
                    case WM_RBUTTONUP:
                        releaseInput();
                        onEvent(Input::PointerReleaseEvent { windowPos, screenPos, Input::MouseButton::RIGHT_BUTTON, controlKeyState() });
                        break;
                    case WM_MBUTTONDOWN:
                        captureInput();
                        onEvent(Input::PointerPressEvent { windowPos, screenPos, Input::MouseButton::MIDDLE_BUTTON, controlKeyState() });
                        break;
                    case WM_MBUTTONUP:
                        releaseInput();
                        onEvent(Input::PointerReleaseEvent { windowPos, screenPos, Input::MouseButton::MIDDLE_BUTTON, controlKeyState() });
                        break;
                    case WM_MOUSEMOVE:
                        onEvent(Input::PointerMoveEvent { windowPos, screenPos, windowPos - mLastKnownMousePos, controlKeyState() });
                        mLastKnownMousePos = windowPos;
                        break;
                    case WM_MOUSEWHEEL:
                        onEvent(Input::AxisEvent { Input::AxisEvent::WHEEL, GET_WHEEL_DELTA_WPARAM(wParam) / float(WHEEL_DELTA), 0.0f, controlKeyState() });
                        break;
                    default:
                        handled = false;
                    }
                } else if (msg >= WM_KEYFIRST && msg <= WM_KEYLAST) {
                    Input::Key::Key keycode = (Input::Key::Key)wParam;
                    UINT scancode = (lParam >> 16) & 0xFF;
                    bool extended = (lParam >> 24) & 0x1;
                    switch (msg) {
                    case WM_KEYDOWN:
                    case WM_SYSKEYDOWN:
                        mKeyDown[keycode] = std::numeric_limits<BYTE>::max();
                        if (keycode == Input::Key::Alt) {
                            mKeyDown[extended ? Input::Key::RAlt : Input::Key::LAlt] = std::numeric_limits<BYTE>::max();
                        }
                        onEvent(Input::KeyPressEvent { keycode, controlKeyState() });
                        break;
                    case WM_KEYUP:
                    case WM_SYSKEYUP:
                        mKeyDown[keycode] = 0;
                        if (keycode == Input::Key::Alt) {
                            mKeyDown[extended ? Input::Key::RAlt : Input::Key::LAlt] = 0;
                        }
                        onEvent(Input::KeyReleaseEvent { keycode, controlKeyState() });
                        break;
                    case WM_CHAR:
                        onEvent(Input::TextInputEvent { static_cast<char32_t>(wParam), controlKeyState() });
                        break;
                    default:
                        handled = false;
                        LOG("Unknown KeyEvent " << msg);
                    }
                } else {
                    switch (msg) {
                    case WM_SIZE:
                        mMinimized = wParam == SIZE_MINIMIZED;
                        if (lParam > 0)
                            onEvent(ResizeEvent { LOWORD(lParam), HIWORD(lParam) });
                        break;
                    case WM_CLOSE:
                        onEvent(CloseEvent {});
                        break;
                    case WM_DESTROY:
                        sWindows.erase((HWND)mHandle);
                        break;
                    case WM_PAINT: {
                        PAINTSTRUCT ps;
                        BeginPaint((HWND)mHandle, &ps);
                        onEvent(RepaintEvent {});
                        EndPaint((HWND)mHandle, &ps);
                        break;
                    }
                    case WM_INPUT: {
                        Input::RawInputDevice &device = Input::handleRawInput((HRAWINPUT)lParam);

                        auto event = device.fetchEvent();

                        std::visit(overloaded {
                                       [&](const Input::NoEvent &) {},
                                       [&](const auto &event) { onEvent(event); } },
                            event);
                        break;
                    }
                    case WM_SYSCOMMAND:
                        if (wParam != SC_KEYMENU)
                            handled = false;
                        break;
                    case WM_SETCURSOR:
                        break;
                    default:
                        handled = false;
                        // LOG_WARNING("Unhandled Event type: " << msg);
                    }
                }

                return handled;
            }

            Input::ControlKeyState controlKeyState() const
            {
                return {
                    (bool)mKeyDown[Input::Key::Shift] || (bool)mKeyDown[Input::Key::LShift] || (bool)mKeyDown[Input::Key::RShift],
                    ((bool)mKeyDown[Input::Key::Control] || (bool)mKeyDown[Input::Key::LControl] || (bool)mKeyDown[Input::Key::RControl]) && !mKeyDown[Input::Key::RAlt],
                    (bool)mKeyDown[Input::Key::Alt] || (bool)mKeyDown[Input::Key::LAlt]
                };
            }

            BYTE mKeyDown[512];
            PlatformVector mLastKnownMousePos;
            bool mMinimized = false;
        };

        void OSWindow::updateImpl()
        {
            MSG msg;
            while (PeekMessage(&msg, (HWND)mHandle, 0U, 0U, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
        }

        PlatformVector OSWindow::size()
        {
            RECT rect;
            auto result = GetWindowRect((HWND)mHandle, &rect);
            assert(result);
            return { rect.right - rect.left, rect.bottom - rect.top };
        }

        PlatformVector OSWindow::renderSize()
        {
            RECT rect;
            auto result = GetClientRect((HWND)mHandle, &rect);
            assert(result);
            return { rect.right - rect.left, rect.bottom - rect.top };
        }

        void OSWindow::close()
        {
            PostMessage((HWND)mHandle, WM_CLOSE, 0, 0);
        }

        void OSWindow::destroy()
        {
            DestroyWindow((HWND)mHandle);
        }

        PlatformVector OSWindow::pos()
        {
            RECT rect;
            auto result = GetWindowRect((HWND)mHandle, &rect);
            assert(result);
            return { rect.left, rect.top };
        }

        PlatformVector OSWindow::renderPos()
        {
            POINT p { 0, 0 };
            auto result = ClientToScreen((HWND)mHandle, &p);
            assert(result);
            return { p.x, p.y };
        }

        void OSWindow::setSize(const PlatformVector &size)
        {
            MoveWindow((HWND)mHandle, pos().x, pos().y, size.x, size.y, true);
        }

        void OSWindow::setRenderSize(const PlatformVector &size)
        {
            RECT r;
            auto result = GetClientRect((HWND)mHandle, &r);
            assert(result);
            RECT r2;
            result = GetWindowRect((HWND)mHandle, &r2);
            assert(result);
            MoveWindow((HWND)mHandle, pos().x, pos().y, size.x + ((r2.right - r2.left) - (r.right - r.left)), size.y + ((r2.bottom - r2.top) - (r.bottom - r.top)), true);
        }

        void OSWindow::setPos(const PlatformVector &pos)
        {
            MoveWindow((HWND)mHandle, pos.x, pos.y, size().x, size().y, true);
        }

        void OSWindow::setRenderPos(const PlatformVector &pos)
        {
            RECT r;
            auto result = GetWindowRect((HWND)mHandle, &r);
            assert(result);
            POINT p { 0, 0 };
            result = ClientToScreen((HWND)mHandle, &p);
            assert(result);
            result = MoveWindow((HWND)mHandle, pos.x - (p.x - r.left), pos.y - (p.y - r.top), size().x, size().y, true);
            assert(result);
        }

        void OSWindow::show()
        {
            ShowWindow((HWND)mHandle, SW_SHOW);
        }

        bool OSWindow::isMinimized()
        {
            return static_cast<WindowsWindow *>(this)->mMinimized;
        }

        bool OSWindow::isMaximized()
        {
            WINDOWPLACEMENT placement;
            auto result = GetWindowPlacement((HWND)mHandle, &placement);
            assert(result);
            return placement.showCmd == SW_MAXIMIZE;
        }

        void OSWindow::focus()
        {
            SetFocus((HWND)mHandle);
        }

        bool OSWindow::hasFocus()
        {
            return GetFocus() == (HWND)mHandle;
        }

        void OSWindow::setTitle(const char *title)
        {
            SetWindowTextA((HWND)mHandle, title);
        }

        std::string OSWindow::title() const
        {
            std::string result;
            result.resize(256);
            result.resize(GetWindowTextA((HWND)mHandle, result.data(), 256));
            return result;
        }

        // Input
        bool OSWindow::isKeyDown(Input::Key::Key key)
        {
            return static_cast<WindowsWindow *>(this)->mKeyDown[key];
        }

        void OSWindow::captureInput()
        {
            SetCapture((HWND)mHandle);
        }

        void OSWindow::releaseInput()
        {
            ReleaseCapture();
        }

        void OSWindow::requestSoftwareKeyboard()
        {
        }

        void OSWindow::releaseSoftwareKeyboard()
        {
        }

        void OSWindow::setCursorIcon(Input::CursorIcon icon)
        {
            SetCursor(LoadCursor(NULL, [](Input::CursorIcon icon) {
                switch (icon) {
                case Input::CursorIcon::Arrow:
                    return IDC_ARROW;
                case Input::CursorIcon::TextInput:
                    return IDC_IBEAM;
                case Input::CursorIcon::ResizeAll:
                    return IDC_SIZEALL;
                case Input::CursorIcon::ResizeNS:
                    return IDC_SIZENS;
                case Input::CursorIcon::ResizeEW:
                    return IDC_SIZEWE;
                case Input::CursorIcon::ResizeNESW:
                    return IDC_SIZENESW;
                case Input::CursorIcon::ResizeNWSE:
                    return IDC_SIZENWSE;
                case Input::CursorIcon::Hand:
                    return IDC_HAND;
                case Input::CursorIcon::NotAllowed:
                    return IDC_NO;
                default:
                    LOG_ERROR("Unhandled cursor icon: " << (int)icon);
                }
            }(icon)));
        }

        std::string OSWindow::getClipboardString()
        {
            std::string result;
            if (OpenClipboard(NULL)) {
                HANDLE handle = GetClipboardData(CF_TEXT);
                if (handle != NULL) {
                    result = (const char *)GlobalLock(handle);
                    GlobalUnlock(handle);
                }
                CloseClipboard();
            }
            return result;
        }

        bool OSWindow::setClipboardString(std::string_view s)
        {
            if (!OpenClipboard(NULL))
                return false;

            HGLOBAL handle = GlobalAlloc(GMEM_MOVEABLE, s.size() + 1);
            if (handle == NULL) {
                CloseClipboard();
                return false;
            }
            char *buffer = (char *)GlobalLock(handle);
            std::strncpy(buffer, s.data(), s.size());
            GlobalUnlock(handle);
            EmptyClipboard();
            if (SetClipboardData(CF_TEXT, handle) == NULL) {
                GlobalFree(handle);
                CloseClipboard();
                return false;
            }
            CloseClipboard();
            return true;
        }

        WindowData OSWindow::data()
        {
            WINDOWPLACEMENT wndpl = { sizeof(WINDOWPLACEMENT) };
            GetWindowPlacement((HWND)mHandle, &wndpl);

            return {
                { wndpl.rcNormalPosition.left, wndpl.rcNormalPosition.top },
                { wndpl.rcNormalPosition.right - wndpl.rcNormalPosition.left,
                    wndpl.rcNormalPosition.bottom - wndpl.rcNormalPosition.top },
                wndpl.showCmd == SW_MAXIMIZE
            };
        }

        static std::unordered_map<HWND, WindowsWindow> sWindows;

        LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

        static LPCWSTR CreateWindowClass()
        {
            SetCursor(LoadCursor(nullptr, IDC_ARROW));

            HINSTANCE hInstance = GetModuleHandle(nullptr);

            // Register class
            WNDCLASSEXW wcex;
            wcex.cbSize = sizeof(WNDCLASSEXW);
            wcex.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
            wcex.lpfnWndProc = WndProc;
            wcex.cbClsExtra = 0;
            wcex.cbWndExtra = 0;
            wcex.hInstance = hInstance;
            wcex.hIcon = LoadIcon(hInstance, (LPCTSTR)IDI_APPLICATION);
            wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
            wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
            wcex.lpszMenuName = nullptr;
            wcex.lpszClassName = L"InterfacesWindowClass";
            wcex.hIconSm = LoadIcon(wcex.hInstance, (LPCTSTR)IDI_APPLICATION);
            if (!RegisterClassExW(&wcex))
                return nullptr;
            return wcex.lpszClassName;
        }

        OSWindow *sCreateWindow(const WindowSettings &settings)
        {
            HWND handle = (HWND)settings.mHandle;
            if (!handle) {
                static LPCWSTR windowClass = CreateWindowClass();

                DWORD style = WS_OVERLAPPEDWINDOW;
                if (settings.mHeadless) {
                    style = WS_POPUP;
                }

                // Create window
                HINSTANCE hInstance = GetModuleHandle(nullptr);
                RECT rc = { 0, 0, (LONG)settings.mData.mSize.x, (LONG)settings.mData.mSize.y };
                AdjustWindowRect(&rc, style, FALSE);
                int x = CW_USEDEFAULT, y = CW_USEDEFAULT;
                if (settings.mData.mPosition.x >= 0 && settings.mData.mPosition.y >= 0) {
                    x = settings.mData.mPosition.x;
                    y = settings.mData.mPosition.y;
                }

                std::wstring title;
                size_t len = strlen(settings.mTitle);
                if (len > 0) {
                    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, settings.mTitle, len, nullptr, 0);
                    if (n <= 0)
                        return {}; // invalid UTF-8
                    title = std::wstring(n, L'\0');
                    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, settings.mTitle, len, title.data(), n);
                }

                handle = CreateWindowW(windowClass, title.c_str(),
                    style,
                    x, y, rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, hInstance,
                    nullptr);
                if (!handle)
                    return nullptr;
            }

            if (settings.mIcon) {
                HICON icon = (HICON)LoadImage(GetModuleHandle(nullptr), (LPCSTR)settings.mIcon, IMAGE_ICON, 0, 0, LR_DEFAULTCOLOR);
                SendMessage(handle, WM_SETICON, ICON_SMALL, (LPARAM)icon);
                SendMessage(handle, WM_SETICON, ICON_BIG, (LPARAM)icon);
                // DestroyIcon(icon);
            }

            if (!settings.mHidden) {
                UINT showCmd = settings.mData.mMaximized ? SW_SHOWMAXIMIZED : SW_SHOW;
                if (settings.mData.mPosition.x >= 0 && settings.mData.mPosition.y >= 0) {
                    WINDOWPLACEMENT wndpl {
                        sizeof(WINDOWPLACEMENT),
                        0,
                        showCmd,
                        { -1, -1 },
                        { -1, -1 },
                        { settings.mData.mPosition.x, settings.mData.mPosition.y,
                            settings.mData.mPosition.x + settings.mData.mSize.x,
                            settings.mData.mPosition.y + settings.mData.mSize.y }
                    };
                    SetWindowPlacement(handle, &wndpl);
                } else {
                    ShowWindow(handle, showCmd);
                }
            }

            Input::setupRawInput(handle);

            auto pib = sWindows.try_emplace(handle, handle);
            assert(pib.second);

            return &pib.first->second;
        }

        static std::vector<MonitorInfo> sBuffer;

        static BOOL __stdcall MonitorEnumerator(HMONITOR monitor, HDC, LPRECT, LPARAM)
        {
            MONITORINFO info;
            info.cbSize = sizeof(info);
            auto result = GetMonitorInfo(monitor, &info);
            assert(result);

            LPRECT rect = &info.rcWork;
            sBuffer.push_back({ rect->left, rect->top, rect->right - rect->left, rect->bottom - rect->top });
            return BOOL(true);
        }

        static void updateMonitors()
        {
            sBuffer.clear();
            auto result = EnumDisplayMonitors(
                NULL, NULL, &MonitorEnumerator,
                NULL);
            assert(result);
        }

        LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
        {
            bool handled = false;
            auto it = sWindows.find(hwnd);
            if (it != sWindows.end()) {
                if (msg == WM_DISPLAYCHANGE) {
                    if (it == sWindows.begin())
                        updateMonitors();
                } else {
                    handled = it->second.handle(msg, wParam, lParam);
                }
            }
            if (handled)
                return 0;
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }

        std::vector<MonitorInfo> listMonitors()
        {
            if (sBuffer.empty())
                updateMonitors();
            return sBuffer;
        }

    }
}
}

#    endif

#endif
