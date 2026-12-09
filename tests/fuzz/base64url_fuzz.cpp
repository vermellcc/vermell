#include <vermell/auth/base64url.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, const std::size_t size) {
    namespace b64 = vermell::auth::base64url;
    const std::string_view text(reinterpret_cast<const char*>(data), size);

    if (const auto decoded = b64::decode(text); decoded.has_value() && b64::encode(*decoded) != text)
        std::abort();

    const auto encoded = b64::encode(std::span(data, size));
    if (const auto back = b64::decode(encoded); !back.has_value() || *back != text)
        std::abort();
    return 0;
}
