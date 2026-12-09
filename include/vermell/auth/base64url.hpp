#ifndef VERMELL_AUTH_BASE64URL_HPP
#define VERMELL_AUTH_BASE64URL_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// Unpadded base64url (RFC 4648 section 5) for JOSE. decode() is canonical: it rejects padding,
// whitespace, foreign characters and non-zero trailing bits. Not constant-time: never decode secrets.
namespace vermell::auth::base64url {

    namespace detail {
        inline constexpr std::string_view alphabet =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

        inline constexpr std::uint8_t invalid = 0xFF;

        inline constexpr std::array<std::uint8_t, 256> reverse = [] {
            std::array<std::uint8_t, 256> table{};
            table.fill(invalid);
            for (std::size_t i = 0; i < alphabet.size(); ++i)
                table[static_cast<unsigned char>(alphabet[i])] = static_cast<std::uint8_t>(i);
            return table;
        }();

        constexpr char symbol(const std::uint32_t bits) noexcept {
            return alphabet[bits & 0x3Fu];
        }
    }

    [[nodiscard]] inline std::string encode(const std::span<const std::uint8_t> bytes) {
        std::string out;
        out.reserve(bytes.size() / 3 * 4 + 3);
        std::size_t i = 0;
        for (; i + 3 <= bytes.size(); i += 3) {
            const std::uint32_t group = (std::uint32_t{bytes[i]} << 16) | (std::uint32_t{bytes[i + 1]} << 8) | bytes[i + 2];
            out += detail::symbol(group >> 18);
            out += detail::symbol(group >> 12);
            out += detail::symbol(group >> 6);
            out += detail::symbol(group);
        }
        if (const std::size_t rest = bytes.size() - i; rest == 1) {
            const std::uint32_t group = std::uint32_t{bytes[i]} << 16;
            out += detail::symbol(group >> 18);
            out += detail::symbol(group >> 12);
        } else if (rest == 2) {
            const std::uint32_t group = (std::uint32_t{bytes[i]} << 16) | (std::uint32_t{bytes[i + 1]} << 8);
            out += detail::symbol(group >> 18);
            out += detail::symbol(group >> 12);
            out += detail::symbol(group >> 6);
        }
        return out;
    }

    [[nodiscard]] inline std::string encode(const std::string_view bytes) {
        return encode(std::span(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()));
    }

    [[nodiscard]] inline std::optional<std::string> decode(const std::string_view text) {
        if (text.size() % 4 == 1)
            return std::nullopt;

        std::string out;
        out.reserve(text.size() / 4 * 3 + 2);
        std::uint32_t group = 0;
        std::size_t filled = 0;
        for (const char ch : text) {
            const std::uint8_t value = detail::reverse[static_cast<unsigned char>(ch)];
            if (value == detail::invalid)
                return std::nullopt;
            group = (group << 6) | value;
            if (++filled == 4) {
                out += static_cast<char>((group >> 16) & 0xFFu);
                out += static_cast<char>((group >> 8) & 0xFFu);
                out += static_cast<char>(group & 0xFFu);
                group = 0;
                filled = 0;
            }
        }
        if (filled == 2) {
            if ((group & 0x0Fu) != 0)
                return std::nullopt;
            out += static_cast<char>((group >> 4) & 0xFFu);
        } else if (filled == 3) {
            if ((group & 0x03u) != 0)
                return std::nullopt;
            out += static_cast<char>((group >> 10) & 0xFFu);
            out += static_cast<char>((group >> 2) & 0xFFu);
        }
        return out;
    }
}

#endif
