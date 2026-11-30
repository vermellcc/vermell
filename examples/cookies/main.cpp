#include <vermell/vermell.h>

#include <sys/random.h>

#include <array>
#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

using vermell::http::Cookie;
using namespace std::chrono_literals;

constexpr const char* SESSION = "__Host-sid";
constexpr std::chrono::seconds SESSION_TTL = 1h;

class Sessions {
    std::mutex mutex_;
    std::unordered_map<std::string, std::chrono::steady_clock::time_point> active_;

public:
    std::optional<std::string> open() {
        std::array<unsigned char, 32> bytes{};
        if (getrandom(bytes.data(), bytes.size(), 0) != static_cast<ssize_t>(bytes.size()))
            return std::nullopt;

        constexpr std::string_view HEX = "0123456789abcdef";
        std::string token;
        for (const unsigned char b : bytes) {
            token += HEX[b / 16u];
            token += HEX[b % 16u];
        }
        std::lock_guard lock(mutex_);
        active_.emplace(token, std::chrono::steady_clock::now() + SESSION_TTL);
        return token;
    }

    bool contains(const std::string& token) {
        std::lock_guard lock(mutex_);
        const auto it = active_.find(token);
        if (it == active_.end())
            return false;
        if (std::chrono::steady_clock::now() < it->second)
            return true;
        active_.erase(it);
        return false;
    }

    void close(const std::string& token) {
        std::lock_guard lock(mutex_);
        active_.erase(token);
    }
};

int main() {
    Router router;
    router.setPort(8080);
    Sessions sessions;

    router.post("/login", {[&](Query& web) {
        if (const auto previous = web.body.cookie(SESSION))
            sessions.close(*previous);
        const auto token = sessions.open();
        if (!token)
            return web.send("could not start session", 500);
        if (!web.setCookie(Cookie(SESSION, *token).max_age(SESSION_TTL))) {
            sessions.close(*token);
            return web.send("could not start session", 500);
        }
        web.send("signed in");
    }});

    router.get("/me", {[&](Query& web) {
        const auto sid = web.body.cookie(SESSION);
        if (!sid || !sessions.contains(*sid))
            return web.send("not signed in", 401);
        web.send("signed in");
    }});

    router.post("/logout", {[&](Query& web) {
        if (const auto sid = web.body.cookie(SESSION))
            sessions.close(*sid);
        if (!web.clearCookie(SESSION))
            return web.send("could not end session", 500);
        web.send("signed out");
    }});

    router.listen();
}
