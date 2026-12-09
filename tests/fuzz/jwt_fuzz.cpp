#include <vermell/auth/base64url.hpp>
#include <vermell/auth/jwt.hpp>

#include <openssl/evp.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>

namespace {
    constexpr std::array<std::uint8_t, 32> secret = {
        1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};

    // Random tokens almost never carry a valid MAC; signing the fuzzed header and payload reaches the checks behind it.
    std::string sign(const std::string_view header, const std::string_view payload) {
        namespace b64 = vermell::auth::base64url;
        std::string token = b64::encode(header) + "." + b64::encode(payload);
        std::array<std::uint8_t, 32> mac{};
        std::size_t written = 0;
        if (EVP_Q_mac(nullptr, "HMAC", nullptr, "SHA256", nullptr, secret.data(), secret.size(),
                      reinterpret_cast<const unsigned char*>(token.data()), token.size(), mac.data(), mac.size(),
                      &written) == nullptr)
            std::abort();
        return token + "." + b64::encode(mac);
    }
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, const std::size_t size) {
    using vermell::auth::Jwt;
    static const auto key = vermell::auth::Hs256Key::from_bytes(secret);
    if (size == 0 || !key.has_value())
        return 0;

    const std::string_view input(reinterpret_cast<const char*>(data) + 1, size - 1);
    // Bits of the first byte pick the policy, so the issuer, audience and time branches are all reached.
    const auto now = std::chrono::system_clock::time_point(std::chrono::seconds((data[0] & 2u) ? 1'700'000'000 : 0));
    vermell::auth::VerifyOptions options{.require_exp = (data[0] & 4u) != 0};
    if (data[0] & 8u)
        options.issuer = "iss";
    if (data[0] & 16u)
        options.audience = "api";
    options.leeway = std::chrono::seconds((data[0] & 32u) ? 300 : 0);

    std::string token(input);
    if (data[0] & 1u) {
        const std::size_t split = input.find('\0');
        token = sign(input.substr(0, split), split == std::string_view::npos ? "" : input.substr(split + 1));
    }

    const auto claims = Jwt::decode(token, *key, options, now);
    if (!claims.has_value())
        return 0;
    if (!claims->is_object())
        std::abort();

    // Anything accepted must survive a round trip through encode with the same claims.
    const auto again = Jwt::encode(*claims, *key);
    if (!again.has_value())
        std::abort();
    // dump() may be longer than the input (1e9 becomes 1000000000), so the size limit does not apply here.
    vermell::auth::VerifyOptions unbounded = options;
    unbounded.max_token_bytes = SIZE_MAX;
    const auto back = Jwt::decode(*again, *key, unbounded, now);
    // Compared through one more parse: -0.0 is written as -0 and reads back as the integer 0.
    const auto normalized = vermell::Json::parse(claims->dump());
    if (!back.has_value() || !normalized.has_value() || back->dump() != normalized->dump())
        std::abort();
    return 0;
}
