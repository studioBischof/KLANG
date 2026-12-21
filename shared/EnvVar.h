#pragma once

#include <charconv>
#include <cstddef>
#include <cstdlib>
#include <optional>
#include <string>
#include <system_error>

// Small helpers for reading environment variables (offline diagnostics and
// test hooks). They hide the MSVC deprecation of std::getenv and keep the
// "unset" case explicit.
namespace klang::env
{

inline std::optional<std::string> read(const char* name)
{
#if defined(_MSC_VER)
    char* value = nullptr;
    size_t length = 0;

    if (_dupenv_s(&value, &length, name) != 0 || value == nullptr)
        return std::nullopt;

    std::string result(value);
    std::free(value);
    return result;
#else
    if (const char* value = std::getenv(name))
        return std::string(value);

    return std::nullopt;
#endif
}

inline bool flag(const char* name)
{
    return read(name).has_value();
}

inline double number(const char* name, double fallback = 0.0)
{
    const auto text = read(name);

    if (! text.has_value() || text->empty())
        return fallback;

    double value = fallback;
    const char* begin = text->data();
    const auto [end, error] =
        std::from_chars(begin, begin + text->size(), value);

    if (error != std::errc {} || end == begin)
        return fallback;

    return value;
}

} // namespace klang::env
