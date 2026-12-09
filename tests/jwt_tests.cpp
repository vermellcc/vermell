#include "../include/vermell/auth/jwt.hpp"
#include "../include/vermell/auth/base64url.hpp"

#include <gtest/gtest.h>

#include <openssl/evp.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace b64 = vermell::auth::base64url;
using vermell::Json;
using vermell::auth::Hs256Key;
using vermell::auth::Jwt;
using vermell::auth::VerifyOptions;
using Clock = std::chrono::system_clock;

// RFC 7515 appendix A.1.
constexpr std::string_view rfc_key_b64 =
    "AyM1SysPpbyDfgZld3umj1qzKObwVMkoqQ-EstJQLr_T-1qS0gZH75aKtMN3Yj0iPS4hcgUuTwjAzZr1Z9CAow";
constexpr std::string_view rfc_token =
    "eyJ0eXAiOiJKV1QiLA0KICJhbGciOiJIUzI1NiJ9"
    ".eyJpc3MiOiJqb2UiLA0KICJleHAiOjEzMDA4MTkzODAsDQogImh0dHA6Ly9leGFtcGxlLmNvbS9pc19yb290Ijp0cnVlfQ"
    ".dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk";
constexpr std::int64_t rfc_exp = 1300819380;
constexpr std::int64_t now_s = 1'700'000'000;

std::vector<std::uint8_t> bytes_of(const std::string_view text) {
    return {text.begin(), text.end()};
}

std::vector<std::uint8_t> test_secret() {
    return bytes_of("0123456789abcdef0123456789abcdef");
}

Hs256Key make_key(const std::vector<std::uint8_t>& secret = test_secret()) {
    auto key = Hs256Key::from_bytes(secret);
    EXPECT_TRUE(key.has_value());
    return std::move(*key);
}

Clock::time_point at(const std::int64_t seconds) {
    return Clock::time_point(std::chrono::seconds(seconds));
}

// Signs arbitrary header and payload text, so the checks after the signature can be reached with any input.
std::string sign(const std::string_view header, const std::string_view payload,
                 const std::vector<std::uint8_t>& secret = test_secret()) {
    std::string token = b64::encode(header) + "." + b64::encode(payload);
    std::array<std::uint8_t, 32> mac{};
    std::size_t written = 0;
    EXPECT_NE(EVP_Q_mac(nullptr, "HMAC", nullptr, "SHA256", nullptr, secret.data(), secret.size(),
                        reinterpret_cast<const unsigned char*>(token.data()), token.size(), mac.data(), mac.size(),
                        &written), nullptr);
    return token + "." + b64::encode(mac);
}

constexpr std::string_view hs256 = R"({"alg":"HS256","typ":"JWT"})";

std::optional<Json> verify(const std::string_view token, const VerifyOptions& options = {}) {
    return Jwt::decode(token, make_key(), options, at(now_s));
}

std::optional<Json> verify_payload(const std::string_view payload, const VerifyOptions& options = {}) {
    return verify(sign(hs256, payload), options);
}

TEST(Jwt, VerifiesTheRfc7515Example) {
    const auto secret = b64::decode(rfc_key_b64);
    ASSERT_TRUE(secret.has_value());
    const auto key = Hs256Key::from_bytes(bytes_of(*secret));
    ASSERT_TRUE(key.has_value());

    const auto claims = Jwt::decode(rfc_token, *key, {.issuer = "joe"}, at(rfc_exp - 1));
    ASSERT_TRUE(claims.has_value());
    EXPECT_EQ(claims->at("iss")->as_string(), "joe");
    EXPECT_TRUE(claims->at("http://example.com/is_root")->as_bool());

    EXPECT_TRUE(Jwt::decode(rfc_token, *key, {}, at(rfc_exp + 29)).has_value());
    EXPECT_FALSE(Jwt::decode(rfc_token, *key, {}, at(rfc_exp + 30)).has_value());
    EXPECT_FALSE(Jwt::decode(rfc_token, *key, {.leeway = std::chrono::seconds(0)}, at(rfc_exp)).has_value());
}

TEST(Jwt, EncodeUsesTheFixedHeaderAndRoundTrips) {
    const auto claims = Json::object({{"sub", "42"}, {"exp", now_s + 60}, {"roles", Json::array({"admin"})}});
    const auto token = Jwt::encode(claims, make_key());
    ASSERT_TRUE(token.has_value());
    EXPECT_TRUE(token->starts_with(b64::encode(hs256) + "."));

    const auto back = verify(*token);
    ASSERT_TRUE(back.has_value());
    EXPECT_EQ(back->dump(), claims.dump());
}

TEST(Jwt, EncodeRejectsNonObjectsAndDuplicateKeys) {
    const auto key = make_key();
    EXPECT_FALSE(Jwt::encode(Json::array({1}), key).has_value());
    EXPECT_FALSE(Jwt::encode(Json("claims"), key).has_value());
    EXPECT_FALSE(Jwt::encode(Json::object({{"exp", 1}, {"exp", 2}}), key).has_value());
}

TEST(Jwt, EncodeRejectsClaimsThatDecodeWouldReject) {
    const auto key = make_key();
    EXPECT_FALSE(Jwt::encode(Json::object({{"exp", 1.5}}), key).has_value());
    EXPECT_FALSE(Jwt::encode(Json::object({{"exp", "1700000060"}}), key).has_value());
    EXPECT_FALSE(Jwt::encode(Json::object({{"nbf", -1}}), key).has_value());
    EXPECT_FALSE(Jwt::encode(Json::object({{"iss", 1}}), key).has_value());
    EXPECT_FALSE(Jwt::encode(Json::object({{"aud", Json::array({})}}), key).has_value());
    EXPECT_FALSE(Jwt::encode(Json::object({{"aud", Json::array({"api", 1})}}), key).has_value());
    EXPECT_TRUE(Jwt::encode(Json::object({{"aud", Json::array({"api"})}, {"exp", 1}}), key).has_value());
}

TEST(Jwt, KeysShorterThan32BytesAreRejected) {
    EXPECT_FALSE(Hs256Key::from_bytes(bytes_of("0123456789abcdef0123456789abcde")).has_value());
    EXPECT_FALSE(Hs256Key::from_bytes({}).has_value());
    EXPECT_TRUE(Hs256Key::from_bytes(test_secret()).has_value());
}

TEST(Jwt, AMovedFromKeyNoLongerSignsOrVerifies) {
    auto key = make_key();
    const auto token = Jwt::encode(Json::object({{"exp", now_s + 60}}), key);
    ASSERT_TRUE(token.has_value());

    const Hs256Key taken = std::move(key);
    EXPECT_TRUE(Jwt::decode(*token, taken, {}, at(now_s)).has_value());
    EXPECT_FALSE(Jwt::decode(*token, key, {}, at(now_s)).has_value());
    EXPECT_FALSE(Jwt::encode(Json::object({}), key).has_value());
}

TEST(Jwt, MoveAssignmentTransfersTheSecret) {
    const auto token = Jwt::encode(Json::object({{"exp", now_s + 60}}), make_key());
    ASSERT_TRUE(token.has_value());

    auto target = make_key(bytes_of("another secret of at least 32 bytes!"));
    auto source = make_key();
    target = std::move(source);
    EXPECT_TRUE(Jwt::decode(*token, target, {}, at(now_s)).has_value());
    EXPECT_FALSE(Jwt::decode(*token, source, {}, at(now_s)).has_value());

    auto& alias = target;
    target = std::move(alias);
    EXPECT_TRUE(Jwt::decode(*token, target, {}, at(now_s)).has_value());
}

TEST(Jwt, ExtremeClocksDoNotOverflow) {
    const std::string token = sign(hs256, R"({"exp":9223372036854775807,"nbf":0,"iat":0})");
    const auto key = make_key();
    EXPECT_FALSE(Jwt::decode(token, key, {}, Clock::time_point::min()).has_value());
    EXPECT_TRUE(Jwt::decode(token, key, {}, at(now_s)).has_value());
    EXPECT_FALSE(Jwt::decode(sign(hs256, R"({"exp":0})"), key, {}, Clock::time_point::max()).has_value());
}

TEST(Jwt, WrongKeyAndTamperingAreRejected) {
    const std::string token = sign(hs256, R"({"exp":1700000060,"sub":"a"})");
    ASSERT_TRUE(verify(token).has_value());

    EXPECT_FALSE(Jwt::decode(token, make_key(bytes_of("another secret of at least 32 bytes!")), {}, at(now_s)).has_value());

    const std::string forged_payload = b64::encode(std::string_view(R"({"exp":1700000060,"sub":"b"})"));
    const std::size_t first = token.find('.');
    const std::size_t second = token.find('.', first + 1);
    std::string tampered = token;
    tampered.replace(first + 1, second - first - 1, forged_payload);
    EXPECT_FALSE(verify(tampered).has_value());

    std::string flipped = token;
    flipped.back() = flipped.back() == 'A' ? 'B' : 'A';
    EXPECT_FALSE(verify(flipped).has_value());
}

TEST(Jwt, MalformedStructureIsRejected) {
    const std::string token = sign(hs256, R"({"exp":1700000060})");
    ASSERT_TRUE(verify(token).has_value());

    EXPECT_FALSE(verify("").has_value());
    EXPECT_FALSE(verify(token.substr(0, token.rfind('.'))).has_value());        // two segments
    EXPECT_FALSE(verify(token.substr(0, token.rfind('.') + 1)).has_value());    // empty signature
    EXPECT_FALSE(verify(token + ".").has_value());                              // four segments
    EXPECT_FALSE(verify(token + "=").has_value());                              // padding
    EXPECT_FALSE(verify(" " + token).has_value());
    EXPECT_FALSE(verify(token, {.max_token_bytes = token.size() - 1}).has_value());
    EXPECT_TRUE(verify(token, {.max_token_bytes = token.size()}).has_value());
}

TEST(Jwt, DefaultSizeLimitIs8192Bytes) {
    const std::string prefix = R"({"exp":1700000060,"pad":")";
    const auto token_with = [&](const std::size_t pad) { return sign(hs256, prefix + std::string(pad, 'a') + "\"}"); };
    std::size_t pad = 0;
    while (token_with(pad + 1).size() <= 8192)
        ++pad;
    EXPECT_EQ(token_with(pad).size(), 8192u);
    EXPECT_TRUE(verify(token_with(pad)).has_value());
    EXPECT_FALSE(verify(token_with(pad + 1)).has_value());
}

TEST(Jwt, SignaturesMustBeExactly32Bytes) {
    const std::string token = sign(hs256, R"({"exp":1700000060})");
    const std::string signing_input = token.substr(0, token.rfind('.'));
    const auto mac = b64::decode(token.substr(token.rfind('.') + 1));
    ASSERT_TRUE(mac.has_value());
    EXPECT_FALSE(verify(signing_input + "." + b64::encode(mac->substr(0, 31))).has_value());
    EXPECT_FALSE(verify(signing_input + "." + b64::encode(*mac + '\0')).has_value());
}

TEST(Jwt, OnlyTheHs256HeaderIsAccepted) {
    constexpr std::string_view payload = R"({"exp":1700000060})";
    EXPECT_TRUE(verify(sign(R"({"alg":"HS256"})", payload)).has_value());
    EXPECT_TRUE(verify(sign(R"({"kid":"k1","alg":"HS256"})", payload)).has_value());

    EXPECT_FALSE(verify(sign(R"({"alg":"none"})", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"({"alg":"HS512"})", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"({"alg":"hs256"})", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"({"typ":"JWT"})", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"({"alg":"HS256","typ":"at+jwt"})", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"({"alg":"HS256","kid":7})", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"({"alg":"HS256","crit":["exp"],"exp":1})", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"({"alg":"HS256","b64":false})", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"({"alg":"HS256","alg":"none"})", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"(["alg","HS256"])", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"("HS256")", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"({})", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"({"alg":"HS256","typ":null})", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"({"alg":"HS256\u0000"})", payload)).has_value());
    EXPECT_FALSE(verify(sign(R"({"alg":"HS256","\u0061lg":"none"})", payload)).has_value());
    EXPECT_TRUE(verify(sign(R"({"\u0061lg":"HS256"})", payload)).has_value());
    EXPECT_TRUE(verify(sign(R"({"alg":"HS256","typ":"jwt"})", payload)).has_value());
    EXPECT_TRUE(verify(sign(R"({"alg":"HS256","kid":""})", payload)).has_value());

    const std::string unsigned_token = b64::encode(std::string_view(R"({"alg":"none"})")) + "." +
                                       b64::encode(payload) + ".";
    EXPECT_FALSE(verify(unsigned_token).has_value());
}

TEST(Jwt, PayloadMustBeAnObjectWithoutDuplicateKeys) {
    EXPECT_FALSE(verify_payload(R"([1,2])").has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060)").has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1,"exp":1700000060})").has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"user":{"role":"a","role":"b"}})").has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"list":[{"x":1,"x":2}]})").has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"\u0065xp":1})").has_value());
    EXPECT_TRUE(verify_payload(R"({"exp":1700000060,"user":{"role":"a"}})").has_value());
}

TEST(Jwt, ExpirationIsRequiredByDefault) {
    EXPECT_FALSE(verify_payload(R"({"sub":"a"})").has_value());
    EXPECT_TRUE(verify_payload(R"({"sub":"a"})", {.require_exp = false}).has_value());
}

TEST(Jwt, TimeClaimsMustBeNonNegativeIntegers) {
    for (const std::string_view payload : {R"({"exp":1700000060.5})", R"({"exp":"1700000060"})", R"({"exp":-1})",
                                           R"({"exp":1700000060,"nbf":true})", R"({"exp":1700000060,"iat":null})",
                                           R"({"exp":1e10})", R"({"exp":9223372036854775808})"})
        EXPECT_FALSE(verify_payload(payload).has_value()) << payload;
}

TEST(Jwt, TimeWindowHonoursTheLeeway) {
    EXPECT_TRUE(verify_payload(R"({"exp":1699999971})").has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1699999970})").has_value());

    EXPECT_TRUE(verify_payload(R"({"exp":1700000600,"nbf":1700000030})").has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000600,"nbf":1700000031})").has_value());

    EXPECT_TRUE(verify_payload(R"({"exp":1700000600,"iat":1700000030})").has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000600,"iat":1700000031})").has_value());

    EXPECT_TRUE(verify_payload(R"({"exp":1700000060})", {.leeway = VerifyOptions::max_leeway}).has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060})", {.leeway = std::chrono::seconds(301)}).has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060})", {.leeway = std::chrono::seconds(-1)}).has_value());
}

TEST(Jwt, IssuerMustMatchWhenConfigured) {
    const VerifyOptions options{.issuer = "auth.example"};
    EXPECT_TRUE(verify_payload(R"({"exp":1700000060,"iss":"auth.example"})", options).has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"iss":"evil.example"})", options).has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060})", options).has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"iss":["auth.example"]})", options).has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"iss":1})").has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"sub":1})").has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"jti":{}})").has_value());
}

TEST(Jwt, AudienceRules) {
    const VerifyOptions options{.audience = "api"};
    EXPECT_TRUE(verify_payload(R"({"exp":1700000060,"aud":"api"})", options).has_value());
    EXPECT_TRUE(verify_payload(R"({"exp":1700000060,"aud":["web","api"]})", options).has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"aud":["web"]})", options).has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"aud":[]})", options).has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"aud":["api",1]})", options).has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"aud":7})", options).has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"aud":{"api":true}})", options).has_value());
    EXPECT_FALSE(verify_payload(R"({"exp":1700000060})", options).has_value());

    EXPECT_FALSE(verify_payload(R"({"exp":1700000060,"aud":"api"})").has_value());
    EXPECT_TRUE(verify_payload(R"({"exp":1700000060})").has_value());
}

}
