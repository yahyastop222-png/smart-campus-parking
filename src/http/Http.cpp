#include "http/Http.h"

#include <cctype>

#include "common/Errors.h"

namespace scp::http {

std::string Request::param(const std::string& key, const std::string& fallback) const {
    const auto inForm = form.find(key);
    if (inForm != form.end()) {
        return inForm->second;
    }
    const auto inQuery = query.find(key);
    if (inQuery != query.end()) {
        return inQuery->second;
    }
    return fallback;
}

bool Request::hasFile(const std::string& key) const {
    const auto found = files.find(key);
    return found != files.end() && !found->second.content.empty();
}

Id Request::idArg(std::size_t index) const {
    if (index >= pathArgs.size() || pathArgs[index].empty() || pathArgs[index].size() > 15) {
        throw NotFoundError("Page not found.");
    }
    for (const char c : pathArgs[index]) {
        if (std::isdigit(static_cast<unsigned char>(c)) == 0) {
            throw NotFoundError("Page not found.");
        }
    }
    return std::stoll(pathArgs[index]);
}

Response Response::html(const std::string& body, int status) {
    Response response;
    response.status = status;
    response.body = body;
    return response;
}

Response Response::text(const std::string& body, const std::string& contentType) {
    Response response;
    response.body = body;
    response.contentType = contentType;
    return response;
}

Response Response::redirect(const std::string& location) {
    Response response;
    response.status = 303;
    response.headers.emplace_back("Location", location);
    return response;
}

Response Response::download(const std::string& body, const std::string& contentType, const std::string& filename) {
    Response response = text(body, contentType);
    response.headers.emplace_back("Content-Disposition", "attachment; filename=\"" + filename + "\"");
    return response;
}

void Router::get(const std::string& pattern, Handler handler) {
    routes_.push_back(Route{"GET", pattern, std::move(handler)});
}

void Router::post(const std::string& pattern, Handler handler) {
    routes_.push_back(Route{"POST", pattern, std::move(handler)});
}

}  // namespace scp::http
