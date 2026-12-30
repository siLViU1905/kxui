#include "kxui/backends/Win32Platform.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>

#include <commctrl.h>
#include <shellapi.h>
#include <windowsx.h>
// The macro would rename ViewportWindows::FindWindow.
#undef FindWindow

#include "../InputKeys.h"
#include "../Log.h"
#include "ViewportWindows.h"

namespace kxui
{
    // Named after the backend, because an application can link several of them.
    namespace details::win32
    {
        constexpr std::wstring_view kViewportClass{L"kxui_viewport"};

        double get_time()
        {
            return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        // The program or DLL that kxui is linked into.
        HINSTANCE get_module()
        {
            static constexpr char kAnchor{};
            HMODULE               module{};
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(&kAnchor), &module);
            return module;
        }

        std::string to_utf8(std::wstring_view text)
        {
            const int   length{static_cast<int>(text.size())};
            std::string result(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr)), '\0');
            WideCharToMultiByte(CP_UTF8, 0, text.data(), length, result.data(), static_cast<int>(result.size()), nullptr, nullptr);
            return result;
        }

        std::wstring to_wide(std::string_view text)
        {
            const int    length{static_cast<int>(text.size())};
            std::wstring result(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), length, nullptr, 0)), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, text.data(), length, result.data(), static_cast<int>(result.size()));
            return result;
        }

        // Keeps the clipboard open for as long as the object exists.
        class ClipboardLock
        {
        public:
            KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(ClipboardLock)

            explicit ClipboardLock(HWND window) : mOpen(false)
            {
                // Other programs, such as clipboard managers, hold it for a moment after every change.
                constexpr int kAttempts{10};
                for (int i{}; i < kAttempts && !mOpen; ++i)
                {
                    if (i > 0)
                        Sleep(1);
                    mOpen = OpenClipboard(window) != FALSE;
                }
            }

            ~ClipboardLock()
            {
                if (mOpen)
                    CloseClipboard();
            }

            explicit operator bool() const
            {
                return mOpen;
            }

        private:
            bool mOpen;
        };

        std::string read_clipboard(HWND window)
        {
            const ClipboardLock lock{window};
            const HANDLE        data{lock ? GetClipboardData(CF_UNICODETEXT) : nullptr};
            const auto*         text{data ? static_cast<const wchar_t*>(GlobalLock(data)) : nullptr};
            if (!text)
                return {};

            // The text ends at the first zero, but another program can have left it out.
            const std::wstring_view available{text, GlobalSize(data) / sizeof(wchar_t)};
            auto                    result{to_utf8(available.substr(0, available.find(L'\0')))};
            GlobalUnlock(data);
            return result;
        }

        void write_clipboard(HWND window, std::string_view text)
        {
            // Windows programs expect both characters at the end of a line.
            std::wstring lines;
            for (const wchar_t character : to_wide(text))
            {
                if (character == L'\n' && !lines.ends_with(L'\r'))
                    lines += L'\r';
                lines += character;
            }

            const size_t  size{lines.size() + 1};
            const HGLOBAL memory{GlobalAlloc(GMEM_MOVEABLE, size * sizeof(wchar_t))};
            if (!memory)
                return;
            if (auto* target{static_cast<wchar_t*>(GlobalLock(memory))})
            {
                std::copy_n(lines.c_str(), size, target);
                GlobalUnlock(memory);
                const ClipboardLock lock{window};
                // The clipboard owns the memory once this succeeds.
                if (lock && EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory))
                    return;
            }
            GlobalFree(memory);
        }

        // The state at the time of the message that is being handled.
        bool is_key_down(int virtualKey)
        {
            return GetKeyState(virtualKey) < 0;
        }

        // Windows reports AltGr as Ctrl and Alt together.
        Modifiers get_modifiers()
        {
            return {is_key_down(VK_SHIFT), is_key_down(VK_CONTROL), is_key_down(VK_MENU)};
        }

        // Characters depend on the keyboard layout, unlike scancodes.
        Key to_character_key(UINT virtualKey, UINT scancode)
        {
            if (virtualKey >= VK_NUMPAD0 && virtualKey <= VK_DIVIDE)
                return Key::Unknown;

            // The upper half only marks dead keys.
            const UINT character{MapVirtualKeyW(virtualKey, MAPVK_VK_TO_CHAR) & 0xffff};
            if (const auto mapped{details::find_character_key(character)}; mapped != Key::Unknown)
                return mapped;

            // The characters of the US layout, for layouts without Latin letters or digits. Spaces are other keys.
            constexpr std::string_view kUsLayout{"1234567890-=  qwertyuiop[]  asdfghjkl;'` \\zxcvbnm,./"};
            constexpr UINT             kFirstScancode{2};
            const UINT                 index{scancode - kFirstScancode};
            return index < kUsLayout.size() ? details::find_character_key(static_cast<unsigned char>(kUsLayout[index])) : Key::Unknown;
        }

        Key to_key(UINT virtualKey, UINT scancode)
        {
            switch (virtualKey)
            {
                case VK_TAB: return Key::Tab;
                case VK_RETURN: return Key::Enter;
                case VK_SPACE: return Key::Space;
                case VK_ESCAPE: return Key::Escape;
                case VK_BACK: return Key::Backspace;
                case VK_DELETE: return Key::Delete;
                case VK_LEFT: return Key::Left;
                case VK_RIGHT: return Key::Right;
                case VK_UP: return Key::Up;
                case VK_DOWN: return Key::Down;
                case VK_HOME: return Key::Home;
                case VK_END: return Key::End;
                case VK_PRIOR: return Key::PageUp;
                case VK_NEXT: return Key::PageDown;
                case VK_INSERT: return Key::Insert;
                default: break;
            }
            if (virtualKey >= VK_F1 && virtualKey <= VK_F12)
                return details::offset_key(Key::F1, static_cast<int>(virtualKey - VK_F1));
            return to_character_key(virtualKey, scancode);
        }

        // The position of the content, without title bar and borders.
        POINT get_client_position(HWND window)
        {
            POINT position{};
            ClientToScreen(window, &position);
            return position;
        }

        void accept_files(HWND window)
        {
            DragAcceptFiles(window, TRUE);
            // Lets Explorer drop files on a program that runs as administrator. The last message has no public name.
            constexpr UINT kCopyGlobalData{0x0049};
            for (const UINT message : {static_cast<UINT>(WM_DROPFILES), static_cast<UINT>(WM_COPYDATA), kCopyGlobalData})
                ChangeWindowMessageFilterEx(window, message, MSGFLT_ALLOW, nullptr);
        }

        // Runs before the window procedure of the host.
        LRESULT CALLBACK main_procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR data)
        {
            if (const auto result{reinterpret_cast<Win32Platform*>(data)->HandleMessage(window, message, wParam, lParam)})
                return *result;
            return DefSubclassProc(window, message, wParam, lParam);
        }

        LRESULT CALLBACK viewport_procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
        {
            if (message == WM_NCCREATE)
                SetWindowLongPtrW(window, GWLP_USERDATA,
                                  reinterpret_cast<LONG_PTR>(reinterpret_cast<const CREATESTRUCTW*>(lParam)->lpCreateParams));

            auto* platform{reinterpret_cast<Win32Platform*>(GetWindowLongPtrW(window, GWLP_USERDATA))};
            if (const auto result{platform ? platform->HandleMessage(window, message, wParam, lParam) : std::nullopt})
                return *result;
            return DefWindowProcW(window, message, wParam, lParam);
        }
    }

    class Win32Platform::Windows : public details::WindowSystem
    {
    public:
        explicit Windows(Win32Platform& platform) : list(platform.mContext, *this), mPlatform(platform)
        {
            WNDCLASSEXW windowClass{};
            windowClass.cbSize = sizeof(windowClass);
            // OpenGL needs a device context that stays the same.
            windowClass.style = CS_OWNDC;
            windowClass.lpfnWndProc = details::win32::viewport_procedure;
            windowClass.hInstance = details::win32::get_module();
            windowClass.lpszClassName = details::win32::kViewportClass.data();
            // Fails when another platform has registered it already, which is just as good.
            RegisterClassExW(&windowClass);
        }

        void* Open(ViewportKind kind, const details::ScreenRect& rect) override
        {
            auto*        main{mPlatform.mWindow};
            std::wstring title(static_cast<size_t>(GetWindowTextLengthW(main)) + 1, L'\0');
            GetWindowTextW(main, title.data(), static_cast<int>(title.size()));

            constexpr DWORD kPopupStyle{WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE};
            const DWORD     style{kind == ViewportKind::Window ? DWORD{WS_EX_APPWINDOW} : kPopupStyle};
            auto* window{
                CreateWindowExW(style, details::win32::kViewportClass.data(), title.c_str(), WS_POPUP, rect.x, rect.y, rect.width,
                                rect.height, nullptr, nullptr, details::win32::get_module(), &mPlatform)
            };
            if (!window)
                return nullptr;

            kinds.emplace(window, kind);
            details::win32::accept_files(window);
            ShowWindow(window, SW_SHOWNOACTIVATE);
            return window;
        }

        void Close(void* window) override
        {
            auto* handle{static_cast<HWND>(window)};
            closeRequests.erase(handle);
            kinds.erase(handle);
            if (mPlatform.mTrackedWindow == handle)
                mPlatform.mTrackedWindow = nullptr;
            SetWindowLongPtrW(handle, GWLP_USERDATA, 0);
            DestroyWindow(handle);
        }

        void Hide(void* window) override
        {
            auto* handle{static_cast<HWND>(window)};
            // A drag can go on after its window has disappeared.
            if (GetCapture() == handle)
                SetCapture(mPlatform.mWindow);
            // Windows would otherwise activate whatever is below, even if it belongs to another program.
            if (GetActiveWindow() == handle)
                SetActiveWindow(GetAncestor(mPlatform.mWindow, GA_ROOT));
            ShowWindow(handle, SW_HIDE);
        }

        void Move(void* window, int x, int y) override
        {
            SetWindowPos(static_cast<HWND>(window), nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }

        void Resize(void* window, int width, int height) override
        {
            SetWindowPos(static_cast<HWND>(window), nullptr, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        }

        details::ScreenRect GetPosition(void* window) const override
        {
            const auto [x, y]{details::win32::get_client_position(static_cast<HWND>(window))};
            return {static_cast<int>(x), static_cast<int>(y)};
        }

        bool TakeCloseRequest(void* window) override
        {
            return closeRequests.erase(static_cast<HWND>(window)) > 0;
        }

        bool IsMousePressed() const override
        {
            return (mPlatform.mPressedButtons & (1u << static_cast<uint32_t>(MouseButton::Left))) != 0;
        }

        double GetTime() const override
        {
            return details::win32::get_time();
        }

        float GetScreenScale() const override
        {
            return mPlatform.GetContentScale();
        }

        // Messages that only the windows of viewports answer.
        std::optional<LRESULT> HandleMessage(HWND window, UINT message)
        {
            const auto found{kinds.find(window)};
            if (found == kinds.end())
                return std::nullopt;

            switch (message)
            {
                case WM_CLOSE:
                    closeRequests.insert(window);
                    return 0;
                case WM_MOUSEACTIVATE:
                    if (found->second != ViewportKind::Window)
                        return MA_NOACTIVATE;
                    break;
                case WM_NCHITTEST:
                    return found->second == ViewportKind::Overlay ? HTTRANSPARENT : HTCLIENT;
                case WM_DPICHANGED:
                    // The size follows the scale of the main window.
                    return 0;
                default:
                    break;
            }
            return std::nullopt;
        }

        // Before the list, whose destructor still closes windows.
        std::set<HWND>               closeRequests;
        std::map<HWND, ViewportKind> kinds;
        details::ViewportWindows     list;

    private:
        Win32Platform& mPlatform;
    };

    Win32Platform::Win32Platform(Context& context, HWND window)
        : mContext(context),
          mWindow(window),
          mCursors{
              {CursorShape::Arrow, LoadCursorW(nullptr, IDC_ARROW)},
              {CursorShape::Hand, LoadCursorW(nullptr, IDC_HAND)},
              {CursorShape::Text, LoadCursorW(nullptr, IDC_IBEAM)},
              {CursorShape::ResizeHorizontal, LoadCursorW(nullptr, IDC_SIZEWE)},
              {CursorShape::ResizeVertical, LoadCursorW(nullptr, IDC_SIZENS)}
          },
          mCursorShape(CursorShape::Arrow),
          mLastFrameTime(details::win32::get_time()),
          mFocusLost(false),
          mProcedureInstalled(false),
          mAcceptedFiles((GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_ACCEPTFILES) != 0),
          mTrackedWindow(nullptr),
          mPressedButtons(0),
          mHighSurrogate(0)
    {
        details::win32::accept_files(window);
        mContext.SetClipboard({
            [window] { return details::win32::read_clipboard(window); },
            [window](const std::string& text) { details::win32::write_clipboard(window, text); }
        });
    }

    Win32Platform::~Win32Platform()
    {
        if (mProcedureInstalled)
            RemoveWindowSubclass(mWindow, details::win32::main_procedure, 0);
        mWindows.reset();
        if (!mAcceptedFiles)
            DragAcceptFiles(mWindow, FALSE);
        mContext.SetClipboard({});
    }

    Result<std::unique_ptr<Win32Platform>> Win32Platform::create(Context& context, HWND window, const Win32PlatformOptions& options)
    {
        if (!IsWindow(window))
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The window does not exist"});
        if (GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId())
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The window belongs to another thread"});
        // Other windows receive text in the code page of the system, which cannot represent every character.
        if (!IsWindowUnicode(window))
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The window class has to come from RegisterClassExW"});
        if (DWORD_PTR existing{}; GetWindowSubclass(window, details::win32::main_procedure, 0, &existing))
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The window already has a Win32Platform"});

        std::unique_ptr<Win32Platform> platform{new Win32Platform(context, window)};
        if (options.viewports)
            platform->mWindows = std::make_unique<Windows>(*platform);
        if (options.installProcedure)
            if (auto result{platform->InstallProcedure()}; !result)
                return std::unexpected(std::move(result.error()));
        KXUI_LOG(Info, "platform", "Win32, {} viewport windows", platform->mWindows ? "with" : "without");
        platform->NewFrame();
        return platform;
    }

    Result<void> Win32Platform::InstallProcedure()
    {
        if (!SetWindowSubclass(mWindow, details::win32::main_procedure, 0, reinterpret_cast<DWORD_PTR>(this)))
            return std::unexpected(Error{ErrorCode::PlatformFailure, "SetWindowSubclass failed"});
        mProcedureInstalled = true;
        return {};
    }

    std::optional<intptr_t> Win32Platform::HandleMessage(HWND window, unsigned int message, uintptr_t wParam, intptr_t lParam)
    {
        if (!IsOwnWindow(window))
            return mWindows ? mWindows->HandleMessage(window, message) : std::nullopt;

        switch (message)
        {
            case WM_MOUSEMOVE:
                TrackMouse(window);
                PushMousePosition(window, lParam);
                break;
            case WM_MOUSELEAVE:
                if (mTrackedWindow == window)
                    mTrackedWindow = nullptr;
                mContext.PushEvent(MouseLeftWindow{mWindows ? mWindows->list.FindViewport(window) : ViewportId::Main});
                break;
            // The class of the window decides whether the second press of a double click has a message of its own.
            case WM_LBUTTONDOWN:
            case WM_LBUTTONDBLCLK:
                HandleButton(window, MouseButton::Left, true, lParam);
                break;
            case WM_LBUTTONUP:
                HandleButton(window, MouseButton::Left, false, lParam);
                break;
            case WM_RBUTTONDOWN:
            case WM_RBUTTONDBLCLK:
                HandleButton(window, MouseButton::Right, true, lParam);
                break;
            case WM_RBUTTONUP:
                HandleButton(window, MouseButton::Right, false, lParam);
                break;
            case WM_MBUTTONDOWN:
            case WM_MBUTTONDBLCLK:
                HandleButton(window, MouseButton::Middle, true, lParam);
                break;
            case WM_MBUTTONUP:
                HandleButton(window, MouseButton::Middle, false, lParam);
                break;
            case WM_CAPTURECHANGED:
                // Something else took the mouse in the middle of a drag, so the release will never arrive.
                if (mPressedButtons != 0 && !IsOwnWindow(reinterpret_cast<HWND>(lParam)))
                {
                    mPressedButtons = 0;
                    mContext.PushEvent(WindowFocusLost{});
                }
                break;
            case WM_MOUSEWHEEL:
                HandleWheel(0.f, static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / WHEEL_DELTA);
                break;
            case WM_MOUSEHWHEEL:
                // Windows counts to the right.
                HandleWheel(-static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / WHEEL_DELTA, 0.f);
                break;
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
                HandleKey(wParam, lParam);
                break;
            case WM_CHAR:
                HandleCharacter(wParam);
                break;
            case WM_UNICHAR:
                // The sender first asks whether the window knows this message.
                if (wParam != UNICODE_NOCHAR)
                    mContext.PushEvent(TextEntered{static_cast<char32_t>(wParam)});
                return TRUE;
            case WM_SYSCHAR:
                // Windows would look for a menu with this letter and beep. Alt+Space opens the menu of the window.
                if (wParam != VK_SPACE && !GetMenu(window))
                    return 0;
                break;
            case WM_SYSCOMMAND:
                // Alt and F10 would move the keyboard to a menu that does not exist, and block the next key.
                if ((wParam & 0xfff0) == SC_KEYMENU && lParam != VK_SPACE && !GetMenu(window))
                    return 0;
                break;
            case WM_SETCURSOR:
                if (LOWORD(lParam) != HTCLIENT)
                    break;
                ApplyCursor();
                return TRUE;
            case WM_KILLFOCUS:
                mFocusLost = true;
                break;
            case WM_DROPFILES:
                HandleDrop(window, wParam);
                return 0;
            default:
                break;
        }
        return window != mWindow ? mWindows->HandleMessage(window, message) : std::nullopt;
    }

    void Win32Platform::NewFrame()
    {
        const double now{details::win32::get_time()};
        mContext.AdvanceTime(static_cast<float>(now - mLastFrameTime));
        mLastFrameTime = now;

        // Empty while the window is minimized.
        RECT area{};
        GetClientRect(mWindow, &area);
        if (area.right > 0 && area.bottom > 0)
        {
            const float scale{GetContentScale()};
            mContext.SetDisplay({static_cast<float>(area.right) / scale, static_cast<float>(area.bottom) / scale}, scale);
            if (mWindows)
                UpdateDesktop();
        }

        // Clicking another window of this application moves the focus, but does not take it away.
        if (std::exchange(mFocusLost, false) && !IsOwnWindow(GetFocus()))
            mContext.PushEvent(WindowFocusLost{});

        const auto shape{mContext.GetCursorShape()};
        if (shape != mCursorShape)
        {
            mCursorShape = shape;
            // Windows only asks for the cursor when the mouse moves. Other windows keep their own.
            if (mTrackedWindow)
                ApplyCursor();
        }
    }

    void Win32Platform::UpdateDesktop()
    {
        const float toLogical{1.f / GetContentScale()};
        const auto  convert{[toLogical](LONG value) { return static_cast<float>(value) * toLogical; }};

        std::vector<RECT> monitors;
        EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR monitor, HDC, LPRECT, LPARAM data) -> BOOL
        {
            MONITORINFO info{};
            info.cbSize = sizeof(info);
            if (GetMonitorInfoW(monitor, &info))
                reinterpret_cast<std::vector<RECT>*>(data)->push_back(info.rcWork);
            return TRUE;
        }, reinterpret_cast<LPARAM>(&monitors));

        std::vector<Rect> areas;
        for (const auto& [left, top, right, bottom] : monitors)
            areas.push_back({convert(left), convert(top), convert(right - left), convert(bottom - top)});

        const auto [x, y]{details::win32::get_client_position(mWindow)};
        mContext.SetDesktop({convert(x), convert(y)}, std::move(areas));
    }

    void Win32Platform::UpdateViewports()
    {
        if (mWindows)
            mWindows->list.Update();
    }

    HWND Win32Platform::GetWindow(ViewportId id) const
    {
        if (id == ViewportId::Main)
            return mWindow;
        return mWindows ? static_cast<HWND>(mWindows->list.FindWindow(id)) : nullptr;
    }

    bool Win32Platform::IsOwnWindow(HWND window) const
    {
        return window && (window == mWindow || (mWindows && mWindows->list.FindViewport(window) != ViewportId::Main));
    }

    float Win32Platform::GetContentScale() const
    {
        const UINT dpi{GetDpiForWindow(mWindow)};
        return dpi > 0 ? static_cast<float>(dpi) / USER_DEFAULT_SCREEN_DPI : 1.f;
    }

    void Win32Platform::ApplyCursor() const
    {
        SetCursor(mCursors.at(mCursorShape));
    }

    void Win32Platform::TrackMouse(HWND window)
    {
        // While a button is down, the window also receives the motion outside of it.
        if (mTrackedWindow == window || mPressedButtons != 0)
            return;

        TRACKMOUSEEVENT track{};
        track.cbSize = sizeof(track);
        track.dwFlags = TME_LEAVE;
        track.hwndTrack = window;
        if (TrackMouseEvent(&track))
            mTrackedWindow = window;
    }

    void Win32Platform::PushMousePosition(HWND window, intptr_t lParam)
    {
        POINT position{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        auto  viewport{ViewportId::Main};
        if (window != mWindow)
        {
            // While a window is dragged, it may have moved since the message, so only the position on the screen counts.
            const DWORD screen{GetMessagePos()};
            const auto  [mainX, mainY]{details::win32::get_client_position(mWindow)};
            position = {GET_X_LPARAM(screen) - mainX, GET_Y_LPARAM(screen) - mainY};
            viewport = mWindows->list.FindViewport(window);
        }
        const Vec2 pixels{static_cast<float>(position.x), static_cast<float>(position.y)};
        mContext.PushEvent(MouseMoved{pixels * (1.f / GetContentScale()), viewport});
    }

    void Win32Platform::HandleButton(HWND window, MouseButton button, bool pressed, intptr_t lParam)
    {
        const uint32_t bit{1u << static_cast<uint32_t>(button)};
        // The pointer can reach a window without a motion message, for example when the window opens below it.
        PushMousePosition(window, lParam);
        if (pressed)
        {
            // Keeps the motion coming when the pointer leaves the window.
            if (mPressedButtons == 0)
                SetCapture(window);
            mPressedButtons |= bit;
            mContext.PushEvent(MousePressed{button, details::win32::get_modifiers()});
            return;
        }

        const bool wasPressed{(mPressedButtons & bit) != 0};
        mPressedButtons &= ~bit;
        mContext.PushEvent(MouseReleased{button});
        if (!wasPressed || mPressedButtons != 0)
            return;

        if (IsOwnWindow(GetCapture()))
            ReleaseCapture();
        // Reports at once when the pointer is outside.
        mTrackedWindow = nullptr;
        TrackMouse(window);
    }

    void Win32Platform::HandleWheel(float x, float y)
    {
        if (x == 0.f && details::win32::is_key_down(VK_SHIFT))
            std::swap(x, y);
        mContext.PushEvent(MouseScrolled{{x, y}});
    }

    void Win32Platform::HandleKey(uintptr_t virtualKey, intptr_t lParam)
    {
        // An input method has already used the key.
        if (virtualKey == VK_PROCESSKEY)
            return;

        const auto flags{HIWORD(lParam)};
        const auto key{details::win32::to_key(static_cast<UINT>(virtualKey), LOBYTE(flags))};
        const bool repeated{(flags & KF_REPEAT) != 0};
        const bool repeatable{key != Key::Enter && key != Key::Space};
        if (!repeated || repeatable)
        {
            const auto [shift, shortcut, alt]{details::win32::get_modifiers()};
            mContext.PushEvent(KeyPressed{key, shift, shortcut, alt});
        }
    }

    void Win32Platform::HandleCharacter(uintptr_t unit)
    {
        const auto character{static_cast<char16_t>(unit)};
        if (IS_HIGH_SURROGATE(character))
        {
            mHighSurrogate = character;
            return;
        }

        const char16_t high{std::exchange(mHighSurrogate, u'\0')};
        char32_t       codepoint{character};
        if (IS_LOW_SURROGATE(character))
        {
            if (high == 0)
                return;
            codepoint = 0x10000 + ((static_cast<char32_t>(high) - 0xd800) << 10) + (static_cast<char32_t>(character) - 0xdc00);
        }

        // Enter, Backspace and Ctrl with a letter arrive as control characters, next to their key.
        const bool isControl{codepoint < 0x20 || (codepoint >= 0x7f && codepoint < 0xa0)};
        if (!isControl)
            mContext.PushEvent(TextEntered{codepoint});
    }

    void Win32Platform::HandleDrop(HWND window, uintptr_t drop)
    {
        auto* handle{reinterpret_cast<HDROP>(drop)};

        // The pointer can reach the window without a motion message while another application drags.
        POINT position{};
        DragQueryPoint(handle, &position);
        const auto [mainX, mainY]{details::win32::get_client_position(mWindow)};
        const auto [windowX, windowY]{details::win32::get_client_position(window)};
        const Vec2 pixels{static_cast<float>(windowX - mainX + position.x), static_cast<float>(windowY - mainY + position.y)};
        mContext.PushEvent(MouseMoved{
            pixels * (1.f / GetContentScale()), mWindows ? mWindows->list.FindViewport(window) : ViewportId::Main
        });

        FilesDropped dropped;
        const UINT   count{DragQueryFileW(handle, 0xffffffff, nullptr, 0)};
        for (UINT i{}; i < count; ++i)
        {
            std::wstring path(DragQueryFileW(handle, i, nullptr, 0), L'\0');
            DragQueryFileW(handle, i, path.data(), static_cast<UINT>(path.size()) + 1);
            dropped.files.emplace_back(path);
        }
        DragFinish(handle);
        mContext.PushEvent(dropped);
    }
}
