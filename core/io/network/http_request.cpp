#include "http_request.h"
#include <algorithm>
#include <cctype>
namespace mex::net {
namespace { std::string lower(std::string s) { for (char &c : s) c = (char)std::tolower((unsigned char)c); return s; } }
bool HTTPRequest::request(const std::string &method, const std::string &url, const Headers &headers, const std::string &body, HTTPResponse &response, std::string &error) const {
    response = {}; error.clear();
    if (method.empty() || method.find_first_of(" \r\n") != std::string::npos) { error = "Invalid HTTP method"; return false; }
    const auto scheme = url.find("://");
    if (scheme == std::string::npos) { error = "URL must include a scheme"; return false; }
    const auto protocol = lower(url.substr(0, scheme));
    if (protocol != "http") { error = protocol == "https" ? "HTTPS requires a TLS-enabled transport; no TLS backend is configured" : "Unsupported URL scheme"; return false; }
    const auto start = scheme + 3;
    const auto slash = url.find('/', start);
    const std::string authority = url.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
    const auto colon = authority.rfind(':');
    const std::string host = colon == std::string::npos ? authority : authority.substr(0, colon);
    int port = 80;
    if (colon != std::string::npos) { try { port = std::stoi(authority.substr(colon + 1)); } catch (...) { error = "Invalid HTTP port"; return false; } }
    if (host.empty() || port < 1 || port > 65535) { error = "Invalid HTTP host or port"; return false; }
    (void)headers; (void)body; (void)timeout_ms; (void)max_response_bytes; (void)tls;
    error = "HTTP transport is not yet connected to the engine socket backend";
    return false;
}
}
