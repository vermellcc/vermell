#include "../../include/vermell/routes.hpp"


vermell::http::WireResponse Query::respond(string body, const std::string_view type, const int status) const {
    return utility_t::prepare(std::move(body), type, headers, status, set_cookies_);
}

bool Query::setCookie(const vermell::http::Cookie& cookie) noexcept {
    if (!last.head.empty() || set_cookies_.size() >= MAX_SET_COOKIES)
        return false;
    try {
        auto value = cookie.str();
        if (!value)
            return false;
        set_cookies_.push_back(std::move(*value));
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool Query::clearCookie(const string& name, const string& path) noexcept {
    try {
        return setCookie(vermell::http::Cookie(name, "").path(path).max_age(std::chrono::seconds{0}));
    } catch (const std::exception&) {
        return false;
    }
}

vermell::http::WireResponse Query::takeData() noexcept    {     return std::move(last);     }
bool    Query::getNext() const noexcept                   {     return next_enable;   }
void    Query::next()    noexcept                         {     next_enable = true;   }
void    Query::lock()    noexcept                         {     next_enable = false;  }


void Query::json(const string& _txt, const std::function<void()>& callback) noexcept {
    last = respond(_txt, "application/json");
    callback();
}
void Query::html(const string& _txt,  const std::function<void()>& callback) noexcept {
    last = respond(_txt, "text/html");
    callback();
}
void  Query::send(const string& _txt,  const std::function<void()>& callback) noexcept {
     last = respond(_txt, "text/plain");
     callback();
}
void Query::json(const string& _txt, const int status, const std::function<void()>& callback) noexcept {
    last = respond(_txt, "application/json", status);
    callback();
}
void Query::html(const string& _txt, const int status,  const std::function<void()>& callback) noexcept {
    last = respond(_txt, "text/html", status);
    callback();
}
void  Query::send(const string& _txt,const int status,  const std::function<void()>& callback) noexcept {
     last = respond(_txt, "text/plain", status);
     callback();
}

void  Query::readFile(const string& path,const string& type, const std::function<void()>& callback) noexcept {
    auto [data, status] = BasicRead::processing(path, render_sec);
    last = respond(std::move(data), type, utility_t::toInt(status));
    callback();
}
void  Query::readFile(const string& path, const std::function<void()>& callback) noexcept {
    auto [data, status] = BasicRead::processing(path, render_sec);
    last = respond(std::move(data), vermell::mime::of(path), utility_t::toInt(status));
    callback();
}
void  Query::file(const string& path, const std::function<void()>& callback) noexcept {
    auto [data, status] = BasicRead::processing(path, render_sec);
    last = respond(std::move(data), vermell::mime::of(path), utility_t::toInt(status));
    callback();
}
void  Query::compose(const string& path, const int reserve, const std::function<void()>& callback) noexcept {
    auto [data, status] = VerReader::processing(path, reserve, render_sec);
    last = respond(std::move(data), vermell::mime::of(path), utility_t::toInt(status));
    callback();
}

void  Query::render(const string& path, const std::function<dataRender(dataRender& data)>& callback) noexcept {
    // Stack-allocated renderer: the rendered body is a temporary and is
    // moved straight into the response (no heap, no copies, nothing to leak).
    dataRender renderer(callback);
    last = respond(renderer.render(path, render_sec), vermell::mime::of(path));
}

bool Query::setHeaders(const string& _body) noexcept {
    if (utility_t::sets_cookie(_body))
        return false;
    headers += _body + "\n";
    return true;
}

bool Query::setHeaders(HEADERS box) noexcept {
    const string block = box.generate();
    if (utility_t::sets_cookie(block))
        return false;
    headers += block;
    return true;
}

long Query::getTimeKey() const noexcept {
    return time_key;
}
void Query::guard(const long &key, string custom_msg) noexcept {
    if(not custom_msg.empty())
      guardMsg = std::move(custom_msg);

    time_key = key;
}

string Query::getGuardMsg() const noexcept {
    return guardMsg;
}


