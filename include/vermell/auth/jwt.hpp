#ifndef VERMELL_AUTH_JWT_HPP
#define VERMELL_AUTH_JWT_HPP

#include "../util/json.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Compact JWS tokens signed with HMAC-SHA256 (RFC 7519 / RFC 7515). Requires the vermell_tls target.
// Verification checks the signature over the raw bytes before parsing anything, accepts only alg "HS256",
// rejects unknown header parameters (crit included), duplicate keys and malformed registered claims.
// Stricter than RFC 7519 on purpose: exp/nbf/iat must be non-negative integers (fractional seconds are rejected).
namespace vermell::auth {

    // Secret for HS256. At least 32 bytes (RFC 7518 section 3.2), move-only, wiped on destruction.
    // from_bytes copies the secret: wiping the caller's buffer is still the caller's job.
    class Hs256Key {
    public:
        static constexpr std::size_t min_bytes = 32;

        [[nodiscard]] static std::optional<Hs256Key> from_bytes(std::span<const std::uint8_t> bytes);

        Hs256Key(const Hs256Key&) = delete;
        Hs256Key& operator=(const Hs256Key&) = delete;
        Hs256Key(Hs256Key&& other) noexcept;
        Hs256Key& operator=(Hs256Key&& other) noexcept;
        ~Hs256Key();

    private:
        explicit Hs256Key(std::vector<std::uint8_t> bytes) noexcept;
        void wipe() noexcept;

        std::vector<std::uint8_t> bytes_;

        friend class Jwt;
    };

    struct VerifyOptions {
        static constexpr std::chrono::seconds max_leeway{300};

        std::optional<std::string> issuer{};   // when set, "iss" must be present and equal
        std::optional<std::string> audience{}; // when set, "aud" must contain it; when unset, "aud" is rejected
        std::chrono::seconds leeway{30};       // clock skew for exp/nbf/iat, 0..max_leeway (otherwise every token fails)
        bool require_exp = true;
        std::size_t max_token_bytes = 8192;
    };

    class Jwt {
    public:
        // Signs claims with header {"alg":"HS256","typ":"JWT"}. std::nullopt when they are not an object, repeat a
        // key, or carry a registered claim decode would reject (exp/nbf/iat not integers >= 0, iss/sub/jti not
        // strings, aud neither a string nor a non-empty array of strings).
        [[nodiscard]] static std::optional<std::string> encode(const Json& claims, const Hs256Key& key);

        // The verified claims, or std::nullopt on any failure (no reason is given on purpose).
        [[nodiscard]] static std::optional<Json> decode(std::string_view token, const Hs256Key& key,
                                                        const VerifyOptions& options = {});
        [[nodiscard]] static std::optional<Json> decode(std::string_view token, const Hs256Key& key,
                                                        const VerifyOptions& options,
                                                        std::chrono::system_clock::time_point now);
    };
}

#endif
