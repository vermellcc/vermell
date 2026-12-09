#include "../include/vermell/auth/base64url.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace b64 = vermell::auth::base64url;

TEST(Base64Url, Rfc4648VectorsWithoutPadding) {
    const std::vector<std::pair<std::string_view, std::string_view>> vectors = {
        {"", ""}, {"f", "Zg"}, {"fo", "Zm8"}, {"foo", "Zm9v"},
        {"foob", "Zm9vYg"}, {"fooba", "Zm9vYmE"}, {"foobar", "Zm9vYmFy"},
    };
    for (const auto& [plain, encoded] : vectors) {
        EXPECT_EQ(b64::encode(plain), encoded);
        const auto decoded = b64::decode(encoded);
        ASSERT_TRUE(decoded.has_value()) << encoded;
        EXPECT_EQ(*decoded, plain);
    }
}

TEST(Base64Url, Rfc7515HeaderExample) {
    constexpr std::string_view header = "{\"typ\":\"JWT\",\r\n \"alg\":\"HS256\"}";
    EXPECT_EQ(b64::encode(header), "eyJ0eXAiOiJKV1QiLA0KICJhbGciOiJIUzI1NiJ9");
}

TEST(Base64Url, Rfc7515KeyRoundTrips) {
    constexpr std::string_view key =
        "AyM1SysPpbyDfgZld3umj1qzKObwVMkoqQ-EstJQLr_T-1qS0gZH75aKtMN3Yj0iPS4hcgUuTwjAzZr1Z9CAow";
    const auto bytes = b64::decode(key);
    ASSERT_TRUE(bytes.has_value());
    EXPECT_EQ(bytes->size(), 64u);
    EXPECT_EQ(static_cast<unsigned char>((*bytes)[0]), 3u);
    EXPECT_EQ(static_cast<unsigned char>((*bytes)[63]), 163u);
    EXPECT_EQ(b64::encode(*bytes), key);
}

TEST(Base64Url, UsesUrlSafeAlphabet) {
    const std::vector<std::uint8_t> bytes = {0xFB, 0xFF, 0xBF};
    EXPECT_EQ(b64::encode(bytes), "-_-_");
    EXPECT_EQ(b64::decode("-_-_"), std::string("\xFB\xFF\xBF"));
}

TEST(Base64Url, EveryByteValueRoundTrips) {
    std::string all;
    for (int c = 0; c < 256; ++c)
        all += static_cast<char>(c);
    for (std::size_t len = 0; len <= all.size(); ++len) {
        const std::string_view slice(all.data(), len);
        const auto encoded = b64::encode(slice);
        EXPECT_EQ(encoded.find('='), std::string::npos);
        EXPECT_EQ(b64::decode(encoded), std::string(slice)) << len;
    }
}

TEST(Base64Url, RejectsPaddingAndWhitespace) {
    for (const std::string_view bad : {"Zg==", "Zm8=", "Zg==Zm9v", "Zm8=Zm9v", "Zm9v=", "Zm9v ", " Zm9v", "Zm\n9v", "Zm\r\n9v", "Zm9v\t"})
        EXPECT_FALSE(b64::decode(bad).has_value()) << bad;
}

TEST(Base64Url, RejectsStandardAlphabetAndForeignBytes) {
    for (const std::string_view bad : std::initializer_list<std::string_view>{"+/+/", "ab+c", "ab/c", "ab.c", "ab%c", "ab\xC3\xA9", "Zm9\x80", "Zm9\xFF", std::string_view("ab\0c", 4)})
        EXPECT_FALSE(b64::decode(bad).has_value()) << bad;
}

TEST(Base64Url, RejectsImpossibleLength) {
    for (const std::string_view bad : {"Z", "Zm9vY", "Zm9vYmFyZ"})
        EXPECT_FALSE(b64::decode(bad).has_value()) << bad;
}

TEST(Base64Url, RejectsNonZeroTrailingBits) {
    EXPECT_EQ(b64::decode("QQ"), std::string("A"));
    for (const std::string_view bad : {"QR", "QX", "Qf"})
        EXPECT_FALSE(b64::decode(bad).has_value()) << bad;
    EXPECT_EQ(b64::decode("QUI"), std::string("AB"));
    for (const std::string_view bad : {"QUJ", "QUK", "QUL"})
        EXPECT_FALSE(b64::decode(bad).has_value()) << bad;
}

TEST(Base64Url, OnlyZeroTrailingBitsAreAcceptedForEverySymbol) {
    constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    int accepted_two = 0;
    int accepted_three = 0;
    for (std::size_t i = 0; i < alphabet.size(); ++i) {
        const std::string two = std::string("Q") + alphabet[i];
        const std::string three = std::string("QU") + alphabet[i];
        if (b64::decode(two).has_value()) {
            ++accepted_two;
            EXPECT_EQ(i % 16, 0u) << two;
        }
        if (b64::decode(three).has_value()) {
            ++accepted_three;
            EXPECT_EQ(i % 4, 0u) << three;
        }
    }
    EXPECT_EQ(accepted_two, 4);
    EXPECT_EQ(accepted_three, 16);
}
