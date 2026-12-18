#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "common/Types.h"
#include "models/User.h"

namespace scp::http {

// A small, library-independent description of an HTTP exchange.
//
// Controllers work with these types only. The actual web server library
// (cpp-httplib) is hidden inside HttpServer.cpp, so swapping it would not
// touch a single controller (Dependency Inversion applied to the web layer).

/// A file sent with a form (vehicle document, evidence photo).
struct UploadedFile {
    std::string filename;
    std::string contentType;
    std::string content;
};

struct Request {
    std::string method;  // "GET" or "POST"
    std::string path;
    std::map<std::string, std::string> query;  // ?key=value
    std::map<std::string, std::string> form;   // submitted form fields
    std::map<std::string, UploadedFile> files;
    std::vector<std::string> pathArgs;  // the (...) groups of the route pattern, in order

    /// A form field, or else a query parameter, or else `fallback`.
    std::string param(const std::string& key, const std::string& fallback = "") const;
    bool hasFile(const std::string& key) const;
    /// The n-th path argument as an id; throws NotFoundError if it is not a number.
    Id idArg(std::size_t index) const;
};

struct Response {
    int status = 200;
    std::string contentType = "text/html; charset=utf-8";
    std::string body;
    std::vector<std::pair<std::string, std::string>> headers;

    static Response html(const std::string& body, int status = 200);
    static Response text(const std::string& body, const std::string& contentType);
    /// "303 See Other": after a POST the browser loads `location` with GET
    /// (the Post/Redirect/Get pattern, so refreshing a page never repeats an action).
    static Response redirect(const std::string& location);
    static Response download(const std::string& body, const std::string& contentType, const std::string& filename);
};

/// What the server remembers about one browser between requests.
struct Session {
    std::string id;
    Id userId = 0;             // 0 = not signed in
    std::string flashMessage;  // shown once on the next page, then cleared
    std::string flashKind;     // "success", "error" or "warning"

    void flash(const std::string& kind, const std::string& message) {
        flashKind = kind;
        flashMessage = message;
    }
};

/// Everything a controller action receives.
struct RequestContext {
    const Request& request;
    Session& session;
    std::shared_ptr<User> user;  // nullptr when nobody is signed in
};

/// Thrown by a controller when a page needs a signed-in user; the server answers with a redirect to /login.
class LoginRequiredError : public std::runtime_error {
public:
    LoginRequiredError() : std::runtime_error("Please sign in to continue.") {}
};

using Handler = std::function<Response(RequestContext&)>;

/// The table of routes: which controller action answers which URL.
class Router {
public:
    struct Route {
        std::string method;
        std::string pattern;  // a regular expression, for example "/member/permits/(\\d+)"
        Handler handler;
    };

    void get(const std::string& pattern, Handler handler);
    void post(const std::string& pattern, Handler handler);
    const std::vector<Route>& routes() const { return routes_; }

private:
    std::vector<Route> routes_;
};

}  // namespace scp::http
