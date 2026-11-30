#ifndef VERMELL_HTTP_COOKIE_HPP
#define VERMELL_HTTP_COOKIE_HPP

#include <algorithm>
#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace vermell::http {

    enum class SameSite { Strict, Lax, None };

    class Cookie {
    public:
        static constexpr size_t MAX_NAME_VALUE_BYTES = 4096;
        static constexpr size_t MAX_ATTRIBUTE_BYTES  = 1024;
        static constexpr std::chrono::seconds MAX_AGE_LIMIT{400LL * 24 * 60 * 60};
        static constexpr size_t MAX_HEADER_BYTES = 16384;
        static constexpr size_t MAX_COOKIES      = 180;

        using Pairs = std::vector<std::pair<std::string, std::string>>;

        Cookie(std::string name, std::string value)
            : name_(std::move(name)), value_(std::move(value)) {}

        Cookie& path(std::string p)        { path_ = std::move(p); return *this; }
        Cookie& domain(std::string d)      { domain_ = std::move(d); return *this; }
        Cookie& max_age(const std::chrono::seconds s) noexcept { max_age_ = s; return *this; }
        Cookie& http_only(const bool on) noexcept { http_only_ = on; return *this; }
        Cookie& secure(const bool on) noexcept    { secure_ = on; return *this; }
        Cookie& same_site(const SameSite s) noexcept { same_site_ = s; return *this; }

        [[nodiscard]] const std::string& name() const noexcept { return name_; }

        [[nodiscard]] bool valid() const noexcept {
            if (!is_token(name_) || !is_cookie_value(value_))
                return false;
            if (name_.size() + value_.size() > MAX_NAME_VALUE_BYTES)
                return false;
            if (!is_path(path_) || (domain_ && !is_domain(*domain_)))
                return false;
            if (max_age_ && (max_age_->count() < 0 || *max_age_ > MAX_AGE_LIMIT))
                return false;
            if (same_site_ == SameSite::None && !secure_)
                return false;
            if (has_prefix(name_, "__Secure-") && !secure_)
                return false;
            if (has_prefix(name_, "__Host-") && (!secure_ || path_ != "/" || domain_))
                return false;
            return true;
        }

        [[nodiscard]] std::optional<std::string> str() const {
            if (!valid())
                return std::nullopt;

            std::string out = name_;
            out += '=';
            out += value_;
            out += "; Path=";
            out += path_;
            if (domain_) {
                out += "; Domain=";
                out += *domain_;
            }
            if (max_age_) {
                out += "; Max-Age=";
                out += std::to_string(max_age_->count());
            }
            if (secure_)
                out += "; Secure";
            if (http_only_)
                out += "; HttpOnly";
            out += "; SameSite=";
            out += same_site_name(same_site_);
            return out;
        }

        [[nodiscard]] static Pairs parse(const std::string_view header) {
            Pairs out;
            if (header.size() > MAX_HEADER_BYTES)
                return out;

            size_t pos = 0;
            while (pos <= header.size()) {
                const size_t semi = header.find(';', pos);
                const std::string_view pair = trim(header.substr(pos, semi == std::string_view::npos ? semi : semi - pos));
                const size_t eq = pair.find('=');
                if (eq != std::string_view::npos) {
                    const std::string_view name  = trim(pair.substr(0, eq));
                    const std::string_view value = trim(pair.substr(eq + 1));
                    const bool fits = name.size() + value.size() <= MAX_NAME_VALUE_BYTES;
                    if (fits && is_token(name) && is_cookie_value(value)) {
                        if (out.size() == MAX_COOKIES)
                            return {};
                        out.emplace_back(name, value);
                    }
                }
                if (semi == std::string_view::npos)
                    break;
                pos = semi + 1;
            }
            return out;
        }

        [[nodiscard]] static std::optional<std::string> find(const Pairs& cookies, const std::string_view name) {
            std::optional<std::string> found;
            for (const auto& [n, v] : cookies) {
                if (n != name)
                    continue;
                if (found)
                    return std::nullopt;
                found = v;
            }
            return found;
        }

    private:
        static std::string_view trim(std::string_view s) noexcept {
            const auto ows = [](const char c) { return c == ' ' || c == '\t'; };
            while (!s.empty() && ows(s.front()))
                s.remove_prefix(1);
            while (!s.empty() && ows(s.back()))
                s.remove_suffix(1);
            return s;
        }

        static constexpr bool is_alnum(const unsigned char c) noexcept {
            return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        }

        static constexpr unsigned char to_lower(const unsigned char c) noexcept {
            return (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c + ('a' - 'A')) : c;
        }

        static bool is_tchar(const unsigned char c) noexcept {
            if (is_alnum(c))
                return true;
            constexpr std::string_view extra = "!#$%&'*+-.^_`|~";
            return extra.find(static_cast<char>(c)) != std::string_view::npos;
        }

        static bool is_token(const std::string_view s) noexcept {
            return !s.empty() && std::all_of(s.begin(), s.end(), [](const char c) {
                return is_tchar(static_cast<unsigned char>(c));
            });
        }

        static bool is_cookie_octet(const unsigned char c) noexcept {
            return c == 0x21 || (c >= 0x23 && c <= 0x2B) || (c >= 0x2D && c <= 0x3A)
                || (c >= 0x3C && c <= 0x5B) || (c >= 0x5D && c <= 0x7E);
        }

        static bool is_cookie_value(std::string_view v) noexcept {
            if (v.size() >= 2 && v.front() == '"' && v.back() == '"')
                v = v.substr(1, v.size() - 2);
            return std::all_of(v.begin(), v.end(), [](const char c) {
                return is_cookie_octet(static_cast<unsigned char>(c));
            });
        }

        static bool is_path(const std::string_view p) noexcept {
            if (p.empty() || p.front() != '/' || p.size() > MAX_ATTRIBUTE_BYTES)
                return false;
            return std::all_of(p.begin(), p.end(), [](const char ch) {
                const auto c = static_cast<unsigned char>(ch);
                return c > 0x20 && c < 0x7F && c != ';' && c != ',';
            });
        }

        static bool is_domain(const std::string_view d) noexcept {
            if (d.empty() || d.size() > 253)
                return false;
            size_t start = 0;
            while (start <= d.size()) {
                const size_t dot = d.find('.', start);
                const std::string_view label = d.substr(start, dot == std::string_view::npos ? d.npos : dot - start);
                if (!is_label(label))
                    return false;
                if (dot == std::string_view::npos)
                    return true;
                start = dot + 1;
            }
            return false;
        }

        static bool is_label(const std::string_view l) noexcept {
            if (l.empty() || l.size() > 63 || l.front() == '-' || l.back() == '-')
                return false;
            return std::all_of(l.begin(), l.end(), [](const char c) {
                return is_alnum(static_cast<unsigned char>(c)) || c == '-';
            });
        }

        static bool has_prefix(const std::string_view s, const std::string_view prefix) noexcept {
            return s.size() >= prefix.size()
                && std::equal(prefix.begin(), prefix.end(), s.begin(), [](const char a, const char b) {
                       return to_lower(static_cast<unsigned char>(a))
                            == to_lower(static_cast<unsigned char>(b));
                   });
        }

        static std::string_view same_site_name(const SameSite s) noexcept {
            switch (s) {
                case SameSite::Strict: return "Strict";
                case SameSite::None:   return "None";
                case SameSite::Lax:    break;
            }
            return "Lax";
        }

        std::string name_;
        std::string value_;
        std::string path_ = "/";
        std::optional<std::string> domain_;
        std::optional<std::chrono::seconds> max_age_;
        bool http_only_ = true;
        bool secure_ = true;
        SameSite same_site_ = SameSite::Lax;
    };

} // namespace vermell::http

#endif // VERMELL_HTTP_COOKIE_HPP
