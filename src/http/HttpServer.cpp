#include "http/HttpServer.h"

#include <exception>
#include <iostream>
#include <utility>

#include <httplib.h>

#include "common/Errors.h"
#include "common/StringUtil.h"
#include "common/Token.h"

namespace scp::http {

namespace {

const char* const kSessionCookie = "scp_session";
const std::size_t kSessionIdBytes = 24;

/// Reads one cookie from the "Cookie: a=1; b=2" request header.
std::string readCookie(const httplib::Request& request, const std::string& name) {
    const std::string header = request.get_header_value("Cookie");
    for (const std::string& part : split(header, ';')) {
        const std::string pair = trim(part);
        const std::size_t equals = pair.find('=');
        if (equals != std::string::npos && pair.substr(0, equals) == name) {
            return pair.substr(equals + 1);
        }
    }
    return "";
}

/// Copies the library's request into our own Request type.
Request toRequest(const httplib::Request& source) {
    Request request;
    request.method = source.method;
    request.path = source.path;

    const bool isUrlEncodedForm = source.method == "POST" && !source.is_multipart_form_data();
    for (const auto& entry : source.params) {
        // httplib merges URL-encoded form fields into `params`.
        (isUrlEncodedForm ? request.form : request.query)[entry.first] = entry.second;
    }
    for (const auto& entry : source.files) {
        const httplib::MultipartFormData& part = entry.second;
        if (part.filename.empty()) {
            request.form[entry.first] = part.content;  // an ordinary field of a multipart form
        } else {
            request.files[entry.first] = UploadedFile{part.filename, part.content_type, part.content};
        }
    }
    for (std::size_t i = 1; i < source.matches.size(); ++i) {
        request.pathArgs.push_back(source.matches[i].str());
    }
    return request;
}

void writeResponse(const Response& source, httplib::Response& target) {
    target.status = source.status;
    for (const auto& header : source.headers) {
        target.set_header(header.first, header.second);
    }
    target.set_header("Cache-Control", "no-store");
    target.set_content(source.body, source.contentType);
}

}  // namespace

// ---------------------------------------------------------------------------
// SessionManager
// ---------------------------------------------------------------------------

Session& SessionManager::findOrCreate(const std::string& sessionId) {
    const auto found = sessions_.find(sessionId);
    if (!sessionId.empty() && found != sessions_.end()) {
        return found->second;
    }
    Session session;
    session.id = randomToken(kSessionIdBytes);
    return sessions_.emplace(session.id, session).first->second;
}

// ---------------------------------------------------------------------------
// HttpServer
// ---------------------------------------------------------------------------

struct HttpServer::Impl {
    httplib::Server server;
    ServerHooks hooks;
    SessionManager sessions;
    // The web server answers requests on several threads, but the application
    // (one SQLite connection, in-memory sessions) is written for one request at
    // a time. This lock lets exactly one request run at once.
    std::mutex requestLock;

    void handle(const Router::Route& route, const httplib::Request& source, httplib::Response& target) {
        const std::lock_guard<std::mutex> guard(requestLock);

        const Request request = toRequest(source);
        Session& session = sessions.findOrCreate(readCookie(source, kSessionCookie));
        RequestContext context{request, session, nullptr};
        Response response;
        try {
            if (hooks.beforeRequest) {
                hooks.beforeRequest();
            }
            if (session.userId != 0) {
                context.user = hooks.loadUser(session.userId);
                if (context.user == nullptr) {
                    session.userId = 0;
                }
            }
            response = route.handler(context);
        } catch (const LoginRequiredError&) {
            session.flash("warning", "Please sign in to continue.");
            response = Response::redirect("/login");
        } catch (const AuthorizationError& error) {
            response = Response::html(hooks.renderError(context, 403, "Not allowed", error.what()), 403);
        } catch (const NotFoundError& error) {
            response = Response::html(hooks.renderError(context, 404, "Not found", error.what()), 404);
        } catch (const DomainError& error) {
            response = Response::html(hooks.renderError(context, 400, "This could not be done", error.what()), 400);
        } catch (const std::exception& error) {
            std::cerr << "Unexpected error on " << request.method << " " << request.path << ": " << error.what()
                      << std::endl;
            response = Response::html(
                hooks.renderError(context, 500, "Something went wrong",
                                  "An unexpected error occurred. The details were written to the console."),
                500);
        }

        response.headers.emplace_back(
            "Set-Cookie", std::string(kSessionCookie) + "=" + session.id + "; Path=/; HttpOnly; SameSite=Lax");
        writeResponse(response, target);
    }

    /// An address that matches no route: answer with our own "Not found" page
    /// instead of the library's empty response.
    void handleUnknownAddress(const httplib::Request& source, httplib::Response& target) {
        if (!target.body.empty()) {
            return;  // one of our own error pages is already in place
        }
        const std::lock_guard<std::mutex> guard(requestLock);
        const Request request = toRequest(source);
        Session& session = sessions.findOrCreate(readCookie(source, kSessionCookie));
        RequestContext context{request, session, nullptr};
        if (session.userId != 0) {
            context.user = hooks.loadUser(session.userId);
        }
        target.set_content(
            hooks.renderError(context, 404, "Page not found", "There is no page at " + request.path + "."),
            "text/html; charset=utf-8");
    }
};

HttpServer::HttpServer(const Router& router, ServerHooks hooks, std::string staticDirectory)
    : impl_(std::make_unique<Impl>()) {
    impl_->hooks = std::move(hooks);
    impl_->server.set_mount_point("/static", staticDirectory);

    Impl* impl = impl_.get();
    impl_->server.set_error_handler([impl](const httplib::Request& request, httplib::Response& response) {
        impl->handleUnknownAddress(request, response);
    });
    for (const Router::Route& route : router.routes()) {
        const auto action = [impl, route](const httplib::Request& request, httplib::Response& response) {
            impl->handle(route, request, response);
        };
        if (route.method == "GET") {
            impl_->server.Get(route.pattern, action);
        } else {
            impl_->server.Post(route.pattern, action);
        }
    }
}

HttpServer::~HttpServer() = default;

bool HttpServer::listen(const std::string& host, int port) {
    return impl_->server.listen(host, port);
}

}  // namespace scp::http
