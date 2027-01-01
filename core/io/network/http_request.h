#pragma once
#include "tls_options.h"
#include <cstdint>
#include <map>
#include <string>
namespace mex::net {
struct HTTPResponse { int status_code = 0; std::string reason; std::map<std::string,std::string> headers; std::string body; bool ok() const noexcept { return status_code >= 200 && status_code < 300; } };
class HTTPRequest {
public:
    using Headers = std::map<std::string,std::string>;
    void set_timeout(std::uint32_t ms) noexcept { timeout_ms = ms; }
    void set_max_response_bytes(std::size_t n) noexcept { max_response_bytes = n; }
    void set_tls_options(const TLSOptions &o) { tls = o; }
    // Synchronous HTTP/1.1 request. HTTPS is rejected until a TLS provider is integrated.
    bool request(const std::string &method, const std::string &url, const Headers &headers, const std::string &body, HTTPResponse &response, std::string &error) const;
    bool get(const std::string &url, HTTPResponse &r, std::string &e) const { return request("GET",url,{},"",r,e); }
private:
    std::uint32_t timeout_ms = 10000; std::size_t max_response_bytes = 8*1024*1024; TLSOptions tls;
};
}
