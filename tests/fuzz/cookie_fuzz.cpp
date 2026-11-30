#include <vermell/http/cookie.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, const std::size_t size) {
    const std::string_view header(reinterpret_cast<const char*>(data), size);
    const auto cookies = vermell::http::Cookie::parse(header);

    if (cookies.size() > vermell::http::Cookie::MAX_COOKIES)
        std::abort();
    for (const auto& [name, value] : cookies) {
        if (name.empty())
            std::abort();
        for (const char ch : name)
            if (const auto c = static_cast<unsigned char>(ch); c <= 0x20 || c >= 0x7F || c == ';' || c == '=')
                std::abort();
        for (const char ch : value)
            if (const auto c = static_cast<unsigned char>(ch); c <= 0x20 || c >= 0x7F || c == ';' || c == ',' || c == '\\')
                std::abort();
        (void)vermell::http::Cookie::find(cookies, name);
    }
    return 0;
}
