#pragma once

#include <cstdint>
#include <expected>
#include <string>

#define KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(ClassName) \
    ClassName(const ClassName&) = delete; \
    ClassName& operator=(const ClassName&) = delete; \
    ClassName(ClassName&&) = delete; \
    ClassName& operator=(ClassName&&) = delete;

namespace kxui
{
    enum class ErrorCode : uint8_t
    {
        InvalidArgument,
        FileNotFound,
        FontLoadFailed,
        PlatformFailure,
        RendererFailure
    };

    struct Error
    {
        ErrorCode   code{};
        std::string message;
    };

    template<typename T>
    using Result = std::expected<T, Error>;
}
