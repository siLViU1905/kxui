#include "WglContext.h"

#include <array>

namespace win32_opengl
{
    namespace details
    {
        using CreateContextAttribs = HGLRC(WINAPI*)(HDC device, HGLRC shared, const int* attributes);

        // From the extensions WGL_ARB_create_context and WGL_ARB_create_context_profile.
        constexpr int kContextMajorVersion{0x2091};
        constexpr int kContextMinorVersion{0x2092};
        constexpr int kContextProfileMask{0x9126};
        constexpr int kContextCoreProfile{0x1};

        // Every window needs the same format to share the context. A window keeps the first one it gets.
        bool set_pixel_format(HDC device)
        {
            if (GetPixelFormat(device) != 0)
                return true;

            PIXELFORMATDESCRIPTOR format{};
            format.nSize = sizeof(format);
            format.nVersion = 1;
            format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
            format.iPixelType = PFD_TYPE_RGBA;
            format.cColorBits = 32;
            const int index{ChoosePixelFormat(device, &format)};
            return index != 0 && SetPixelFormat(device, index, &format);
        }
    }

    WglContext::WglContext() : mContext(nullptr), mSwapInterval(nullptr)
    {
    }

    WglContext::~WglContext()
    {
        wglMakeCurrent(nullptr, nullptr);
        if (mContext)
            wglDeleteContext(mContext);
    }

    kxui::Result<std::unique_ptr<WglContext>> WglContext::create(HWND window)
    {
        auto* const device{GetDC(window)};
        if (!details::set_pixel_format(device))
            return win32_support::make_error("SetPixelFormat");

        // The function for newer contexts can only be looked up while an old one is current.
        auto* const legacy{wglCreateContext(device)};
        if (!legacy || !wglMakeCurrent(device, legacy))
            return win32_support::make_error("wglCreateContext");
        const auto createContext{reinterpret_cast<details::CreateContextAttribs>(get_function("wglCreateContextAttribsARB"))};

        std::unique_ptr<WglContext> context{new WglContext()};
        constexpr std::array        attributes{
            details::kContextMajorVersion, 3,
            details::kContextMinorVersion, 3,
            details::kContextProfileMask, details::kContextCoreProfile,
            0
        };
        if (createContext)
            context->mContext = createContext(device, nullptr, attributes.data());
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(legacy);
        if (!context->mContext || !wglMakeCurrent(device, context->mContext))
            return win32_support::make_error("wglCreateContextAttribsARB");

        context->mSwapInterval = reinterpret_cast<SwapInterval>(get_function("wglSwapIntervalEXT"));
        context->MakeCurrent(window, true);
        return context;
    }

    void WglContext::MakeCurrent(HWND window, bool waitForDisplay) const
    {
        auto* const device{GetDC(window)};
        if (details::set_pixel_format(device) && wglMakeCurrent(device, mContext) && mSwapInterval)
            mSwapInterval(waitForDisplay ? 1 : 0);
    }

    void WglContext::swap_buffers(HWND window)
    {
        SwapBuffers(GetDC(window));
    }

    kxui::GlFunction WglContext::get_function(const char* name)
    {
        // Only knows what was added after OpenGL 1.1. The older functions come from the library itself.
        if (auto* const function{wglGetProcAddress(name)})
            return reinterpret_cast<kxui::GlFunction>(function);
        return reinterpret_cast<kxui::GlFunction>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), name));
    }
}
