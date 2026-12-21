#pragma once
#include <cstdint>
#include <string>
namespace mex::net {
// TLS policy/configuration. TLS is not negotiated by the current socket backend.
struct TLSOptions {
    bool verify_peer = true;
    bool allow_self_signed = false;
    std::string ca_file;
    std::string client_certificate;
    std::string client_private_key;
    std::string server_name;
    std::uint32_t handshake_timeout_ms = 10000;
    bool is_configured() const noexcept;
    bool validate(std::string &error) const;
};
}
