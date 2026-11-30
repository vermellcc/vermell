#include "../include/vermell/http/cookie.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <string>

using vermell::http::Cookie;
using vermell::http::SameSite;
using namespace std::chrono_literals;

namespace {

    bool is_cookie_octet(const unsigned char c) {
        return c == 0x21 || (c >= 0x23 && c <= 0x2B) || (c >= 0x2D && c <= 0x3A)
            || (c >= 0x3C && c <= 0x5B) || (c >= 0x5D && c <= 0x7E);
    }

    bool is_tchar(const unsigned char c) {
        const std::string extra = "!#$%&'*+-.^_`|~";
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
            || extra.find(static_cast<char>(c)) != std::string::npos;
    }

}

TEST(CookieBuilder, SecureDefaults) {
    EXPECT_EQ(Cookie("sid", "abc").str(), "sid=abc; Path=/; Secure; HttpOnly; SameSite=Lax");
}

TEST(CookieBuilder, AllAttributes) {
    const auto out = Cookie("sid", "abc")
                         .path("/app")
                         .domain("example.com")
                         .max_age(3600s)
                         .same_site(SameSite::Strict)
                         .str();
    EXPECT_EQ(out, "sid=abc; Path=/app; Domain=example.com; Max-Age=3600; Secure; HttpOnly; SameSite=Strict");
}

TEST(CookieBuilder, ValueAcceptsOnlyCookieOctets) {
    for (int b = 0; b < 256; ++b) {
        const auto c = static_cast<unsigned char>(b);
        const std::string value = std::string("a") + static_cast<char>(c) + "b";
        EXPECT_EQ(Cookie("n", value).valid(), is_cookie_octet(c)) << "byte " << b;
    }
}

TEST(CookieBuilder, NameAcceptsOnlyTokenChars) {
    for (int b = 0; b < 256; ++b) {
        const auto c = static_cast<unsigned char>(b);
        const std::string name = std::string("a") + static_cast<char>(c) + "b";
        EXPECT_EQ(Cookie(name, "v").valid(), is_tchar(c)) << "byte " << b;
    }
}

TEST(CookieBuilder, InjectionIsRejectedNotTruncated) {
    EXPECT_EQ(Cookie("sid", "abc\r\nSet-Cookie: evil=1").str(), std::nullopt);
    EXPECT_EQ(Cookie("sid", "abc; Domain=evil.com").str(), std::nullopt);
    EXPECT_EQ(Cookie("sid", std::string("abc\0def", 7)).str(), std::nullopt);
    EXPECT_EQ(Cookie("sid", "a").path("/x; HttpOnly=0").str(), std::nullopt);
    EXPECT_EQ(Cookie("sid", "a").path("/x\r\nX: y").str(), std::nullopt);
    EXPECT_EQ(Cookie("sid", "a").domain("a.com; Secure").str(), std::nullopt);
}

TEST(CookieBuilder, EmptyAndQuotedValues) {
    EXPECT_TRUE(Cookie("n", "").valid());
    EXPECT_TRUE(Cookie("n", "\"abc\"").valid());
    EXPECT_TRUE(Cookie("n", "\"\"").valid());
    EXPECT_FALSE(Cookie("n", "\"").valid());
    EXPECT_FALSE(Cookie("n", "\"abc").valid());
    EXPECT_FALSE(Cookie("n", "\"a\"b\"").valid());
    EXPECT_FALSE(Cookie("", "v").valid());
}

TEST(CookieBuilder, SizeLimits) {
    const std::string name = "n";
    EXPECT_TRUE(Cookie(name, std::string(Cookie::MAX_NAME_VALUE_BYTES - 1, 'a')).valid());
    EXPECT_FALSE(Cookie(name, std::string(Cookie::MAX_NAME_VALUE_BYTES, 'a')).valid());
    EXPECT_TRUE(Cookie("n", "v").path("/" + std::string(Cookie::MAX_ATTRIBUTE_BYTES - 1, 'p')).valid());
    EXPECT_FALSE(Cookie("n", "v").path("/" + std::string(Cookie::MAX_ATTRIBUTE_BYTES, 'p')).valid());
}

TEST(CookieBuilder, PathRules) {
    EXPECT_FALSE(Cookie("n", "v").path("").valid());
    EXPECT_FALSE(Cookie("n", "v").path("app").valid());
    EXPECT_FALSE(Cookie("n", "v").path("/a b").valid());
    EXPECT_FALSE(Cookie("n", "v").path("/a,b").valid());
    EXPECT_FALSE(Cookie("n", "v").path("/\x7f").valid());
    EXPECT_FALSE(Cookie("n", "v").path("/\xc3\xa9").valid());
    EXPECT_TRUE(Cookie("n", "v").path("/a/b-c_d.e~f").valid());
}

TEST(CookieBuilder, DomainRules) {
    EXPECT_TRUE(Cookie("n", "v").domain("sub.example.com").valid());
    EXPECT_TRUE(Cookie("n", "v").domain("x-y.example").valid());
    EXPECT_FALSE(Cookie("n", "v").domain("").valid());
    EXPECT_FALSE(Cookie("n", "v").domain(".example.com").valid());
    EXPECT_FALSE(Cookie("n", "v").domain("example.com.").valid());
    EXPECT_FALSE(Cookie("n", "v").domain("a..b").valid());
    EXPECT_FALSE(Cookie("n", "v").domain("-a.com").valid());
    EXPECT_FALSE(Cookie("n", "v").domain("a-.com").valid());
    EXPECT_FALSE(Cookie("n", "v").domain("a_b.com").valid());
    EXPECT_FALSE(Cookie("n", "v").domain("ex\xc3\xa1mple.com").valid());
    EXPECT_FALSE(Cookie("n", "v").domain(std::string(64, 'a') + ".com").valid());
    const std::string l63(63, 'a');
    EXPECT_TRUE(Cookie("n", "v").domain(l63 + "." + l63 + "." + l63 + "." + std::string(61, 'a')).valid());
    EXPECT_FALSE(Cookie("n", "v").domain(l63 + "." + l63 + "." + l63 + "." + std::string(62, 'a')).valid());
}

TEST(CookieBuilder, MaxAgeRules) {
    EXPECT_EQ(Cookie("n", "v").max_age(0s).str(), "n=v; Path=/; Max-Age=0; Secure; HttpOnly; SameSite=Lax");
    EXPECT_TRUE(Cookie("n", "v").max_age(Cookie::MAX_AGE_LIMIT).valid());
    EXPECT_FALSE(Cookie("n", "v").max_age(Cookie::MAX_AGE_LIMIT + 1s).valid());
    EXPECT_FALSE(Cookie("n", "v").max_age(-1s).valid());
}

TEST(CookieBuilder, SameSiteNoneRequiresSecure) {
    EXPECT_FALSE(Cookie("n", "v").same_site(SameSite::None).secure(false).valid());
    EXPECT_EQ(Cookie("n", "v").same_site(SameSite::None).str(), "n=v; Path=/; Secure; HttpOnly; SameSite=None");
}

TEST(CookieBuilder, InsecureFlagsAreExplicit) {
    EXPECT_EQ(Cookie("n", "v").secure(false).http_only(false).str(), "n=v; Path=/; SameSite=Lax");
}

TEST(CookieBuilder, SecurePrefix) {
    EXPECT_TRUE(Cookie("__Secure-sid", "v").valid());
    EXPECT_FALSE(Cookie("__Secure-sid", "v").secure(false).valid());
    EXPECT_FALSE(Cookie("__secure-sid", "v").secure(false).valid());
}

TEST(CookieBuilder, HostPrefix) {
    EXPECT_TRUE(Cookie("__Host-sid", "v").valid());
    EXPECT_FALSE(Cookie("__Host-sid", "v").secure(false).valid());
    EXPECT_FALSE(Cookie("__Host-sid", "v").path("/app").valid());
    EXPECT_FALSE(Cookie("__Host-sid", "v").domain("example.com").valid());
    EXPECT_FALSE(Cookie("__HOST-sid", "v").domain("example.com").valid());
}
