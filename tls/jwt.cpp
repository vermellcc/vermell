#include "vermell/auth/jwt.hpp"

#include "vermell/auth/base64url.hpp"

#include <openssl/core_names.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/params.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace vermell::auth {

    namespace {
        constexpr std::size_t mac_bytes = 32;
        constexpr std::string_view encoded_header = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9"; // {"alg":"HS256","typ":"JWT"}

        using Mac = std::array<std::uint8_t, mac_bytes>;

        // Fetched once: a fetch by name takes the provider store lock, and decode runs on every request.
        EVP_MAC* hmac_algorithm() noexcept {
            static EVP_MAC* const algorithm = EVP_MAC_fetch(nullptr, "HMAC", nullptr);
            return algorithm;
        }

        // Wiped when it goes out of scope: the expected MAC for an attacker's input is a valid signature for it.
        struct WipedMac {
            Mac bytes{};
            WipedMac() = default;
            WipedMac(const WipedMac&) = delete;
            WipedMac& operator=(const WipedMac&) = delete;
            ~WipedMac() { OPENSSL_cleanse(bytes.data(), bytes.size()); }
        };

        bool hmac_sha256(const std::span<const std::uint8_t> key, const std::string_view data, WipedMac& out) {
            EVP_MAC* const algorithm = hmac_algorithm();
            if (algorithm == nullptr)
                return false;
            const std::unique_ptr<EVP_MAC_CTX, decltype(&EVP_MAC_CTX_free)> ctx(EVP_MAC_CTX_new(algorithm),
                                                                                &EVP_MAC_CTX_free);
            if (ctx == nullptr)
                return false;
            std::array<char, 7> digest{"SHA256"};
            const std::array<OSSL_PARAM, 2> params = {
                OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_DIGEST, digest.data(), 0),
                OSSL_PARAM_construct_end(),
            };
            std::size_t written = 0;
            return EVP_MAC_init(ctx.get(), key.data(), key.size(), params.data()) == 1 &&
                   EVP_MAC_update(ctx.get(), reinterpret_cast<const unsigned char*>(data.data()), data.size()) == 1 &&
                   EVP_MAC_final(ctx.get(), out.bytes.data(), &written, out.bytes.size()) == 1 && written == mac_bytes;
        }

        // Json::parse keeps duplicate keys; a token with two "exp" (or two "alg") must not reach the checks.
        bool has_duplicate_keys(const Json& value) {
            if (value.is_array())
                return std::ranges::any_of(value.as_array(), has_duplicate_keys);
            if (!value.is_object())
                return false;
            const auto& members = value.as_object();
            std::vector<std::string_view> keys;
            keys.reserve(members.size());
            for (const auto& [key, member] : members) {
                if (has_duplicate_keys(member))
                    return true;
                keys.emplace_back(key);
            }
            std::ranges::sort(keys);
            return std::ranges::adjacent_find(keys) != keys.end();
        }

        std::optional<Json> parse_segment(const std::string_view segment) {
            const auto text = base64url::decode(segment);
            if (!text.has_value())
                return std::nullopt;
            auto json = Json::parse(*text);
            if (!json.has_value() || !json->is_object() || has_duplicate_keys(*json))
                return std::nullopt;
            return json;
        }

        // Media types compare case-insensitively (RFC 7515 section 4.1.9); ASCII only, independent of the locale.
        bool is_jwt_media_type(const std::string_view typ) noexcept {
            constexpr std::string_view jwt = "jwt";
            return typ.size() == jwt.size() && std::ranges::equal(typ, jwt, [](const char a, const char b) {
                       return (a >= 'A' && a <= 'Z' ? static_cast<char>(a - 'A' + 'a') : a) == b;
                   });
        }

        bool header_is_allowed(const Json& header) {
            bool has_alg = false;
            for (const auto& [name, value] : header.as_object()) {
                if (name == "alg") {
                    if (!value.is_string() || value.as_string() != "HS256")
                        return false;
                    has_alg = true;
                } else if (name == "typ") {
                    if (!value.is_string() || !is_jwt_media_type(value.as_string()))
                        return false;
                } else if (name == "kid") {
                    if (!value.is_string())
                        return false;
                } else {
                    return false; // crit, jku, x5u, jwk, b64... nothing else is understood, so nothing else is accepted
                }
            }
            return has_alg;
        }

        // NumericDate restricted to non-negative integers; absent is fine, any other shape is not.
        bool numeric_date(const Json& claims, const std::string_view name, std::optional<std::int64_t>& out) {
            const Json* value = claims.at(name);
            if (value == nullptr)
                return true;
            if (!value->is_int() || value->as_int() < 0)
                return false;
            out = value->as_int();
            return true;
        }

        bool optional_string(const Json& claims, const std::string_view name) {
            const Json* value = claims.at(name);
            return value == nullptr || value->is_string();
        }

        bool times_are_valid(const Json& claims, const VerifyOptions& options, const std::int64_t now) {
            std::optional<std::int64_t> exp;
            std::optional<std::int64_t> nbf;
            std::optional<std::int64_t> iat;
            if (!numeric_date(claims, "exp", exp) || !numeric_date(claims, "nbf", nbf) || !numeric_date(claims, "iat", iat))
                return false;
            if (options.require_exp && !exp.has_value())
                return false;

            // Every claim is >= 0 and leeway <= 300, so none of these subtractions can overflow.
            const std::int64_t leeway = options.leeway.count();
            if (exp.has_value() && now - leeway >= *exp)
                return false;
            if (nbf.has_value() && *nbf - leeway > now)
                return false;
            if (iat.has_value() && *iat - leeway > now)
                return false;
            return true;
        }

        // "aud" is a string or a non-empty array of strings.
        bool audience_is_well_formed(const Json& claims) {
            const Json* aud = claims.at("aud");
            if (aud == nullptr || aud->is_string())
                return true;
            return aud->is_array() && aud->size() != 0 &&
                   std::ranges::all_of(aud->as_array(), [](const Json& item) { return item.is_string(); });
        }

        // Shape of the registered claims, shared by encode and decode so one never accepts what the other rejects.
        bool registered_claims_are_well_formed(const Json& claims) {
            std::optional<std::int64_t> ignored;
            return optional_string(claims, "iss") && optional_string(claims, "sub") && optional_string(claims, "jti") &&
                   audience_is_well_formed(claims) && numeric_date(claims, "exp", ignored) &&
                   numeric_date(claims, "nbf", ignored) && numeric_date(claims, "iat", ignored);
        }

        bool audience_is_valid(const Json& claims, const std::optional<std::string>& expected) {
            const Json* aud = claims.at("aud");
            if (aud == nullptr)
                return !expected.has_value();
            if (!expected.has_value())
                return false; // a token scoped to some audience is not valid for a verifier that names none
            if (aud->is_string())
                return aud->as_string() == *expected;
            return std::ranges::any_of(aud->as_array(), [&](const Json& item) { return item.as_string() == *expected; });
        }

        bool claims_are_valid(const Json& claims, const VerifyOptions& options, const std::int64_t now) {
            if (!registered_claims_are_well_formed(claims))
                return false;
            if (options.issuer.has_value()) {
                const Json* iss = claims.at("iss");
                if (iss == nullptr || iss->as_string() != *options.issuer)
                    return false;
            }
            return audience_is_valid(claims, options.audience) && times_are_valid(claims, options, now);
        }
    }

    Hs256Key::Hs256Key(std::vector<std::uint8_t> bytes) noexcept : bytes_(std::move(bytes)) {}

    std::optional<Hs256Key> Hs256Key::from_bytes(const std::span<const std::uint8_t> bytes) {
        if (bytes.size() < min_bytes)
            return std::nullopt;
        return Hs256Key(std::vector<std::uint8_t>(bytes.begin(), bytes.end()));
    }

    Hs256Key::Hs256Key(Hs256Key&& other) noexcept : bytes_(std::move(other.bytes_)) {
        other.bytes_.clear();
    }

    Hs256Key& Hs256Key::operator=(Hs256Key&& other) noexcept {
        if (this != &other) {
            wipe();
            bytes_ = std::move(other.bytes_);
            other.bytes_.clear();
        }
        return *this;
    }

    Hs256Key::~Hs256Key() {
        wipe();
    }

    void Hs256Key::wipe() noexcept {
        if (!bytes_.empty())
            OPENSSL_cleanse(bytes_.data(), bytes_.size());
        bytes_.clear();
    }

    std::optional<std::string> Jwt::encode(const Json& claims, const Hs256Key& key) {
        if (key.bytes_.size() < Hs256Key::min_bytes || !claims.is_object() || has_duplicate_keys(claims) ||
            !registered_claims_are_well_formed(claims))
            return std::nullopt;

        std::string token(encoded_header);
        token += '.';
        token += base64url::encode(claims.dump());
        WipedMac mac;
        if (!hmac_sha256(key.bytes_, token, mac))
            return std::nullopt;
        token += '.';
        token += base64url::encode(mac.bytes);
        return token;
    }

    std::optional<Json> Jwt::decode(const std::string_view token, const Hs256Key& key, const VerifyOptions& options) {
        return decode(token, key, options, std::chrono::system_clock::now());
    }

    std::optional<Json> Jwt::decode(const std::string_view token, const Hs256Key& key, const VerifyOptions& options,
                                    const std::chrono::system_clock::time_point now) {
        if (key.bytes_.size() < Hs256Key::min_bytes || options.leeway < std::chrono::seconds::zero() ||
            options.leeway > VerifyOptions::max_leeway || token.empty() || token.size() > options.max_token_bytes)
            return std::nullopt;

        const std::size_t first = token.find('.');
        const std::size_t second = first == std::string_view::npos ? first : token.find('.', first + 1);
        if (second == std::string_view::npos || token.find('.', second + 1) != std::string_view::npos)
            return std::nullopt;

        // Authenticate the exact bytes received before any JSON is parsed.
        const auto signature = base64url::decode(token.substr(second + 1));
        if (!signature.has_value() || signature->size() != mac_bytes)
            return std::nullopt;
        WipedMac mac;
        if (!hmac_sha256(key.bytes_, token.substr(0, second), mac) ||
            CRYPTO_memcmp(mac.bytes.data(), signature->data(), mac_bytes) != 0)
            return std::nullopt;

        const auto header = parse_segment(token.substr(0, first));
        if (!header.has_value() || !header_is_allowed(*header))
            return std::nullopt;
        auto claims = parse_segment(token.substr(first + 1, second - first - 1));
        if (!claims.has_value())
            return std::nullopt;

        const std::int64_t seconds = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
        if (!claims_are_valid(*claims, options, seconds))
            return std::nullopt;
        return claims;
    }
}
