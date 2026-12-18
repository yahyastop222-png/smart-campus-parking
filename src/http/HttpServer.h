#pragma once

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "http/Http.h"

namespace scp::http {

/// Keeps one Session per browser, identified by a random cookie value.
/// Sessions live in memory, so signing in is needed again after a restart.
class SessionManager {
public:
    /// The session for this cookie value; a new one if the value is empty or unknown.
    Session& findOrCreate(const std::string& sessionId);

private:
    std::map<std::string, Session> sessions_;
};

/// The pieces of the application the server needs, passed in as functions so
/// that this class depends on neither the services nor the views.
struct ServerHooks {
    /// Loads the signed-in user for a session (nullptr if the account is gone).
    std::function<std::shared_ptr<User>(Id userId)> loadUser;
    /// Builds a complete error page.
    std::function<std::string(RequestContext& context, int status, const std::string& title,
                              const std::string& message)>
        renderError;
    /// Called before every request, for time-driven housekeeping.
    std::function<void()> beforeRequest;
};

/// ADAPTER between the cpp-httplib library and our Router/Request/Response types.
/// This is the only class that knows which web server library is used.
class HttpServer {
public:
    HttpServer(const Router& router, ServerHooks hooks, std::string staticDirectory);
    ~HttpServer();
    HttpServer(const HttpServer&) = delete;
    HttpServer& operator=(const HttpServer&) = delete;

    /// Serves requests until the program is stopped. Returns false if the port could not be opened.
    bool listen(const std::string& host, int port);

private:
    struct Impl;  // hides httplib from every file that includes this header
    std::unique_ptr<Impl> impl_;
};

}  // namespace scp::http
