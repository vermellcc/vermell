#include "../include/vermell/http/cookie.hpp"
#include "../include/vermell/request/request.hpp"
#include "../include/vermell/routes.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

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
    EXPECT_FALSE(Cookie("n", R"("a"b")").valid());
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

namespace {

    Cookie::Pairs pairs(std::initializer_list<std::pair<const char*, const char*>> list) {
        Cookie::Pairs out;
        for (const auto& [n, v] : list)
            out.emplace_back(n, v);
        return out;
    }

    Request with_headers(std::vector<std::pair<std::string, std::string>> headers) {
        Request r;
        r.setHeaders(std::move(headers));
        return r;
    }

}

TEST(CookieParser, BasicPairs) {
    EXPECT_EQ(Cookie::parse("a=1; b=2"), pairs({{"a", "1"}, {"b", "2"}}));
    EXPECT_EQ(Cookie::parse("a=1;b=2"), pairs({{"a", "1"}, {"b", "2"}}));
    EXPECT_EQ(Cookie::parse(" \ta = 1 ;\tb=2 "), pairs({{"a", "1"}, {"b", "2"}}));
    EXPECT_EQ(Cookie::parse(""), Cookie::Pairs{});
}

TEST(CookieParser, ValuesAreKeptVerbatim) {
    EXPECT_EQ(Cookie::parse("a=\"x\"; b=; c=x=y"), pairs({{"a", "\"x\""}, {"b", ""}, {"c", "x=y"}}));
}

TEST(CookieParser, MalformedPairsAreDropped) {
    EXPECT_EQ(Cookie::parse("novalue; =nameless; a b=1; ok=1"), pairs({{"ok", "1"}}));
    EXPECT_EQ(Cookie::parse("a=has space; b=x,y; c=x\\y; d=\"q; e=1"), pairs({{"e", "1"}}));
    EXPECT_EQ(Cookie::parse(std::string("a=x\0y; b=1", 10)), pairs({{"b", "1"}}));
    EXPECT_EQ(Cookie::parse("a=\xc3\xa9; b=1"), pairs({{"b", "1"}}));
    EXPECT_EQ(Cookie::parse(";;; ; a=1 ;;"), pairs({{"a", "1"}}));
}

TEST(CookieParser, LimitsRejectTheWholeHeader) {
    std::string many;
    for (size_t i = 0; i < Cookie::MAX_COOKIES; ++i)
        many += "c" + std::to_string(i) + "=v; ";
    EXPECT_EQ(Cookie::parse(many).size(), Cookie::MAX_COOKIES);
    EXPECT_TRUE(Cookie::parse(many + "extra=v").empty());

    const std::string big = "a=1" + std::string(Cookie::MAX_HEADER_BYTES - 3, ' ');
    EXPECT_EQ(Cookie::parse(big).size(), 1U);
    EXPECT_TRUE(Cookie::parse(big + " ").empty());
}

TEST(CookieParser, OversizedPairIsDropped) {
    const std::string fits = "a=" + std::string(Cookie::MAX_NAME_VALUE_BYTES - 1, 'x');
    EXPECT_EQ(Cookie::parse(fits + "; b=1").size(), 2U);
    EXPECT_EQ(Cookie::parse(fits + "x; b=1"), pairs({{"b", "1"}}));
}

TEST(CookieParser, FindRejectsAmbiguousNames) {
    const auto jar = Cookie::parse("sid=attacker; other=1; sid=victim");
    EXPECT_EQ(Cookie::find(jar, "sid"), std::nullopt);
    EXPECT_EQ(Cookie::find(jar, "other"), "1");
    EXPECT_EQ(Cookie::find(jar, "missing"), std::nullopt);
}

TEST(CookieParser, NamesAreCaseSensitive) {
    const auto jar = Cookie::parse("SID=a; sid=b");
    EXPECT_EQ(Cookie::find(jar, "SID"), "a");
    EXPECT_EQ(Cookie::find(jar, "sid"), "b");
}

TEST(RequestCookie, ReadsFromCookieHeader) {
    const Request r = with_headers({{"Host", "x"}, {"cookie", "sid=abc; theme=dark"}});
    EXPECT_EQ(r.cookie("sid"), "abc");
    EXPECT_EQ(r.cookie("theme"), "dark");
    EXPECT_EQ(r.cookie("none"), std::nullopt);
}

TEST(RequestCookie, MergesRepeatedCookieHeaders) {
    const Request r = with_headers({{"Cookie", "a=1"}, {"Cookie", "b=2"}});
    EXPECT_EQ(r.cookie("a"), "1");
    EXPECT_EQ(r.cookie("b"), "2");
}

TEST(RequestCookie, DuplicateAcrossHeadersIsAmbiguous) {
    const Request r = with_headers({{"Cookie", "sid=a"}, {"Cookie", "sid=b"}});
    EXPECT_EQ(r.cookie("sid"), std::nullopt);
}

TEST(RequestCookie, NoCookieHeader) {
    EXPECT_EQ(with_headers({{"Host", "x"}}).cookie("sid"), std::nullopt);
}

namespace {

    size_t count(const std::string& haystack, const std::string& needle) {
        size_t n = 0;
        for (size_t pos = haystack.find(needle); pos != std::string::npos; pos = haystack.find(needle, pos + 1))
            ++n;
        return n;
    }

}

TEST(QueryCookie, SetCookieReachesTheResponseHead) {
    Query q;
    EXPECT_TRUE(q.setCookie(Cookie("sid", "abc")));
    EXPECT_TRUE(q.clearCookie("old"));
    q.send("ok");
    const std::string head = q.takeData().head;
    EXPECT_NE(head.find("Set-Cookie: sid=abc; Path=/; Secure; HttpOnly; SameSite=Lax\r\n"), std::string::npos);
    EXPECT_NE(head.find("Set-Cookie: old=; Path=/; Max-Age=0; Secure; HttpOnly; SameSite=Lax\r\n"), std::string::npos);
}

TEST(QueryCookie, InvalidCookieIsRejected) {
    Query q;
    EXPECT_FALSE(q.setCookie(Cookie("sid", "a\r\nX-Evil: 1")));
    EXPECT_FALSE(q.setCookie(Cookie("sid", "v").same_site(SameSite::None).secure(false)));
    EXPECT_FALSE(q.clearCookie("bad name"));
    EXPECT_FALSE(q.clearCookie("sid", "no-slash"));
    q.send("ok");
    const std::string head = q.takeData().head;
    EXPECT_EQ(head.find("Set-Cookie"), std::string::npos);
    EXPECT_EQ(head.find("X-Evil"), std::string::npos);
}

TEST(QueryCookie, SetCookieAfterSendIsRejected) {
    Query q;
    q.send("ok");
    EXPECT_FALSE(q.setCookie(Cookie("late", "v")));
    EXPECT_EQ(q.takeData().head.find("late"), std::string::npos);
}

TEST(QueryCookie, LimitPerResponse) {
    Query q;
    for (size_t i = 0; i < Query::MAX_SET_COOKIES; ++i)
        EXPECT_TRUE(q.setCookie(Cookie("c" + std::to_string(i), "v")));
    EXPECT_FALSE(q.setCookie(Cookie("overflow", "v")));
    q.send("ok");
    const std::string head = q.takeData().head;
    EXPECT_EQ(count(head, "Set-Cookie: "), Query::MAX_SET_COOKIES);
    EXPECT_EQ(head.find("overflow"), std::string::npos);
}

TEST(QueryCookie, EveryResponseKindCarriesCookies) {
    Query a;
    EXPECT_TRUE(a.setCookie(Cookie("k", "v")));
    a.json("{}", 201);
    EXPECT_NE(a.takeData().head.find("Set-Cookie: k=v;"), std::string::npos);

    Query b;
    EXPECT_TRUE(b.setCookie(Cookie("k", "v")));
    b.html("<p></p>");
    EXPECT_NE(b.takeData().head.find("Set-Cookie: k=v;"), std::string::npos);
}

TEST(QueryCookie, LegacySetHeadersCannotSetCookies) {
    for (const std::string& line : {std::string("Set-Cookie: sid=evil"), std::string("set-cookie: sid=evil"),
                                   std::string("SET-COOKIE:sid=evil"), std::string(" Set-Cookie : sid=evil"),
                                   std::string("Set-Cookie\t: sid=evil"), std::string("Set-Cookie\x01: sid=evil"),
                                   std::string("Set-Cookie\r: sid=evil"), std::string("Set-Cookie\x7f: sid=evil"),
                                   std::string("Set-Cookie\0x: sid=evil", 22), std::string("Set-Cookie\x0b junk: sid=evil")}) {
        Query q;
        EXPECT_FALSE(q.setHeaders(line)) << line;
        EXPECT_FALSE(q.setHeaders(HEADERS{"X-Ok: 1", line})) << line;
        q.send("ok");
        const std::string head = q.takeData().head;
        EXPECT_EQ(head.find("evil"), std::string::npos) << line;
        EXPECT_EQ(head.find("X-Ok"), std::string::npos) << line;
    }
}

TEST(QueryCookie, LegacySetHeadersStillWorks) {
    Query q;
    EXPECT_TRUE(q.setHeaders("X-Set-Cookie-Info: fine"));
    EXPECT_TRUE(q.setHeaders(HEADERS{"X-A: 1", "Cookie-Policy: strict"}));
    EXPECT_TRUE(q.setCookie(Cookie("sid", "ok")));
    q.send("ok");
    const std::string head = q.takeData().head;
    EXPECT_NE(head.find("X-Set-Cookie-Info: fine\r\n"), std::string::npos);
    EXPECT_NE(head.find("X-A: 1\r\n"), std::string::npos);
    EXPECT_NE(head.find("Cookie-Policy: strict\r\n"), std::string::npos);
    EXPECT_EQ(count(head, "Set-Cookie: "), 1U);
}

TEST(QueryCookie, PrepareDropsRawSetCookieLines) {
    const auto wire = utility_t::prepare("b", "text/plain", "X-A: 1\nSet-Cookie: sid=evil\nset-cookie : x=y\n");
    EXPECT_EQ(wire.head.find("evil"), std::string::npos);
    EXPECT_EQ(wire.head.find("x=y"), std::string::npos);
    EXPECT_NE(wire.head.find("X-A: 1\r\n"), std::string::npos);
}
