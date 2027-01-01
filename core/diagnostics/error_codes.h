#pragma once
#include <cstdint>
namespace mex::diagnostics {
enum class ErrorCode : std::uint32_t {
    None = 0, InvalidArgument, OutOfMemory, InvalidState, NotFound,
    IoError, NetworkError, SerializationError, Unsupported, Internal
};
constexpr const char* error_code_name(ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::None: return "None";
    case ErrorCode::InvalidArgument: return "InvalidArgument";
    case ErrorCode::OutOfMemory: return "OutOfMemory";
    case ErrorCode::InvalidState: return "InvalidState";
    case ErrorCode::NotFound: return "NotFound";
    case ErrorCode::IoError: return "IoError";
    case ErrorCode::NetworkError: return "NetworkError";
    case ErrorCode::SerializationError: return "SerializationError";
    case ErrorCode::Unsupported: return "Unsupported";
    case ErrorCode::Internal: return "Internal";
    }
    return "Unknown";
}
}
