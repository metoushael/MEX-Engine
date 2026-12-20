#include "tls_options.h"
namespace mex::net {
bool TLSOptions::is_configured() const noexcept { return !ca_file.empty() || !client_certificate.empty() || !client_private_key.empty() || !server_name.empty(); }
bool TLSOptions::validate(std::string &error) const {
    if (handshake_timeout_ms == 0) { error = "TLS handshake timeout must be greater than zero"; return false; }
    if (client_certificate.empty() != client_private_key.empty()) { error = "Client certificate and private key must be provided together"; return false; }
    error.clear(); return true;
}
}
