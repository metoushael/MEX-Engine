#pragma once
#include "core/diagnostics/error_codes.h"
#define MEX_RETURN_IF_FALSE(condition, error_value) do { if (!(condition)) return (error_value); } while (false)
#define MEX_RETURN_IF_ERROR(expression) do { const auto mex_error_result = (expression); if (mex_error_result != ::mex::diagnostics::ErrorCode::None) return mex_error_result; } while (false)
